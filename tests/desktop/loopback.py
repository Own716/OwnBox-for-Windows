"""Local integration test. The test SOCKS server can only connect to this process's HTTP server."""
import http.server
import json
import os
import pathlib
import socket
import socketserver
import subprocess
import sys
import threading
import time

ADDR = "127.0.0.1"
FEED = 19287
HOP = 19099
INBOUND = 19100
counts = {"profile": 0, "subscription": 0, "origin": 0, "hop": 0}


class Origin(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/subscription":
            counts["subscription"] += 1
            print("User-Agent from migrated group", self.headers.get("User-Agent"), flush=True)
            content = (b"socks5://127.0.0.1:19099#Loopback-A\n"
                       b"socks5://127.0.0.1:19098#Loopback-B\n")
        elif self.path == "/profile":
            counts["profile"] += 1
            content = (pathlib.Path(__file__).resolve().parents[2] / "res/routing/Bypass_China").read_bytes()
            # The live preset uses the legacy link scheme. Exercise the same parser offline.
            content = content.replace(b"ownbox://route/", b"throne://route/", 1)
        elif self.path == "/probe":
            counts["origin"] += 1
            content = b"OwnBox-loopback-ok\n"
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(content)))
        self.end_headers()
        self.wfile.write(content)


def receive(conn, size):
    data = bytearray()
    while len(data) < size:
        chunk = conn.recv(size - len(data))
        if not chunk:
            raise RuntimeError("unexpected EOF")
        data.extend(chunk)
    return bytes(data)


class Hop(socketserver.BaseRequestHandler):
    def handle(self):
        sock = self.request
        sock.settimeout(6)
        version, count = receive(sock, 2)
        assert version == 5 and 0 in receive(sock, count)
        sock.sendall(b"\x05\x00")
        assert receive(sock, 4) == b"\x05\x01\x00\x01"
        assert receive(sock, 6) == socket.inet_aton(ADDR) + FEED.to_bytes(2, "big")
        counts["hop"] += 1
        with socket.create_connection((ADDR, FEED), timeout=5) as target:
            sock.sendall(b"\x05\x00\x00\x01" + b"\x00" * 6)
            data = b""
            while b"\r\n\r\n" not in data and len(data)<16384:
                chunk = sock.recv(4096)
                if not chunk:
                    return
                data += chunk
            target.sendall(data)
            while chunk := target.recv(4096):
                sock.sendall(chunk)


def request():
    with socket.create_connection((ADDR, INBOUND), timeout=5) as client:
        client.sendall(b"\x05\x01\x00")
        assert receive(client, 2) == b"\x05\x00"
        client.sendall(b"\x05\x01\x00\x01"+socket.inet_aton(ADDR)+FEED.to_bytes(2, "big"))
        resp = receive(client, 4)
        assert resp[:2] == b"\x05\x00", resp
        receive(client, {1: 4, 4: 16}[resp[3]] + 2)
        client.sendall(b"GET /probe HTTP/1.0\r\nHost: localhost\r\nConnection: close\r\n\r\n")
        content = b""
        while block := client.recv(4096):
            content += block
        assert b"200 OK" in content and content.endswith(b"OwnBox-loopback-ok\n")


def main():
    socketserver.ThreadingTCPServer.allow_reuse_address = True
    servers = (http.server.ThreadingHTTPServer((ADDR, FEED), Origin),
               socketserver.ThreadingTCPServer((ADDR, HOP), Hop))
    for server in servers:
        threading.Thread(target=server.serve_forever, daemon=True).start()
    output = pathlib.Path(sys.argv[1])
    subprocess.run(sys.argv[2:], env=dict(os.environ, UPDATE_TEST="1"), check=True)
    nodes = json.loads((output/"test-nodes.json").read_bytes())
    config = {"inbounds":[{"type":"socks", "listen":ADDR, "listen_port":INBOUND}],
              "outbounds":nodes}
    assert nodes[0]["type"]=="socks" and nodes[0]["server"]==ADDR and nodes[0]["server_port"]==HOP
    print("Reloaded outbounds", [o["type"] for o in nodes], flush=True)
    cfg = output/"probe.json"
    cfg.write_text(json.dumps(config, ensure_ascii=False))
    core = subprocess.Popen([os.environ["LOCAL_CORE"],str(cfg)],stdout=subprocess.PIPE,text=True)
    try:
        assert core.stdout.readline().strip()=="READY"
        started = time.perf_counter()
        for _ in range(10):
            request()
        print("10 successful requests in %.2f ms" % (1000*(time.perf_counter()-started)))
        print(counts)
        assert counts == {"profile":4,"subscription":1,"hop":10,"origin":10}
    finally:
        core.terminate()
        core.wait(10)
        for server in servers:
            server.shutdown()
            server.server_close()


if __name__ == "__main__":
    main()
