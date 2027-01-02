package rpc

import (
	"bufio"
	"context"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/http/httptest"
	"net/url"
	"strings"
	"sync/atomic"
	"testing"
	"time"

	"OwnBoxCore/gen"
	"OwnBoxCore/internal/autoselect"
	"OwnBoxCore/internal/boxmain"
	"OwnBoxCore/internal/routetest"
	"OwnBoxCore/internal/rulesets"

	"github.com/sagernet/sing-box/common/trafficcontrol"
	"github.com/sagernet/sing-box/option"
	"github.com/sagernet/sing/service"
	"google.golang.org/protobuf/proto"
)

// framedRPCClient speaks OwnBox's exact little-endian pipe IPC framing against rpc.Serve:
// req  [uint32 reqId][uint16 methodLen][method][uint32 payloadLen][payload]
// resp [uint32 reqId][uint8 status][uint32 dataLen][data]
type framedRPCClient struct {
	conn net.Conn
	seq  atomic.Uint32
}

func (c *framedRPCClient) call(t *testing.T, method string, req proto.Message, resp proto.Message) {
	t.Helper()
	payload, err := proto.Marshal(req)
	if err != nil {
		t.Fatalf("marshal %s request: %v", method, err)
	}
	id := c.seq.Add(1)
	if err := binary.Write(c.conn, binary.LittleEndian, id); err != nil {
		t.Fatalf("write reqId for %s: %v", method, err)
	}
	if err := binary.Write(c.conn, binary.LittleEndian, uint16(len(method))); err != nil {
		t.Fatalf("write methodLen for %s: %v", method, err)
	}
	if _, err := c.conn.Write([]byte(method)); err != nil {
		t.Fatalf("write method %s: %v", method, err)
	}
	if err := binary.Write(c.conn, binary.LittleEndian, uint32(len(payload))); err != nil {
		t.Fatalf("write payloadLen for %s: %v", method, err)
	}
	if len(payload) > 0 {
		if _, err := c.conn.Write(payload); err != nil {
			t.Fatalf("write payload for %s: %v", method, err)
		}
	}
	var hdr [9]byte
	if _, err := io.ReadFull(c.conn, hdr[:]); err != nil {
		t.Fatalf("read response header for %s: %v", method, err)
	}
	gotID := binary.LittleEndian.Uint32(hdr[0:4])
	status := hdr[4]
	dataLen := binary.LittleEndian.Uint32(hdr[5:9])
	data := make([]byte, dataLen)
	if dataLen > 0 {
		if _, err := io.ReadFull(c.conn, data); err != nil {
			t.Fatalf("read response body for %s: %v", method, err)
		}
	}
	if gotID != id {
		t.Fatalf("mismatched reqId for %s: got %d want %d", method, gotID, id)
	}
	if status != 0 {
		t.Fatalf("RPC %s returned status %d: %s", method, status, string(data))
	}
	if err := proto.Unmarshal(data, resp); err != nil {
		t.Fatalf("unmarshal %s response: %v", method, err)
	}
}

func freeTCPPort(t *testing.T) int {
	t.Helper()
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatalf("allocate free tcp port: %v", err)
	}
	defer ln.Close()
	return ln.Addr().(*net.TCPAddr).Port
}

func TestOfficialSingBoxSchemaMatrix(t *testing.T) {
	// Validates every major OwnBox-generated config shape against official sing-box v1.15.0-beta.8.
	validConfigs := []struct {
		name string
		cfg  map[string]any
	}{
		{
			name: "vless_reality_ws_grpc_vmess_ss_trojan_hy2_tuic_anytls_ssh_naive_socks_http",
			cfg: map[string]any{
				"log":         map[string]any{"level": "warn", "disabled": true},
				"certificate": map[string]any{"store": "system"},
				"dns": map[string]any{
					"servers": []any{
						map[string]any{"tag": "dns-local", "type": "local"},
						map[string]any{"tag": "dns-direct", "type": "udp", "server": "223.5.5.5", "domain_resolver": "dns-local"},
						map[string]any{"tag": "dns-remote", "type": "https", "server": "1.1.1.1", "path": "/dns-query", "domain_resolver": "dns-local", "detour": "proxy"},
						map[string]any{"tag": "dns-hosts", "type": "hosts"},
						map[string]any{"tag": "dns-fake", "type": "fakeip", "inet4_range": "198.18.0.0/15", "inet6_range": "2001:db8::/32"},
					},
					"rules": []any{
						map[string]any{"domain": []string{"example.local"}, "action": "predefined", "query_type": "AAAA", "rcode": "NXDOMAIN"},
						map[string]any{"action": "evaluate", "server": "dns-direct", "tag": "race0-0"},
						map[string]any{"match_response": "race0-0", "response_rcode": "NOERROR", "action": "respond", "race": true},
						map[string]any{"query_type": []string{"A", "AAAA"}, "action": "route", "server": "dns-fake"},
					},
					"cache_capacity": 4096,
					"optimistic":     map[string]any{"enabled": true, "timeout": "1h"},
				},
				"outbounds": []any{
					map[string]any{"type": "direct", "tag": "direct"},
					map[string]any{
						"type": "vless", "tag": "proxy", "server": "198.51.100.1", "server_port": 443,
						"uuid": "11111111-1111-1111-1111-111111111111", "flow": "xtls-rprx-vision",
						"tls": map[string]any{
							"enabled": true, "server_name": "example.com",
							"utls":    map[string]any{"enabled": true, "fingerprint": "chrome"},
							"reality": map[string]any{"enabled": true, "public_key": "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", "short_id": "01020304"},
						},
					},
					map[string]any{
						"type": "vless", "tag": "vless-ws", "server": "198.51.100.2", "server_port": 443,
						"uuid":      "11111111-1111-1111-1111-111111111111",
						"tls":       map[string]any{"enabled": true, "server_name": "example.com"},
						"transport": map[string]any{"type": "ws", "path": "/ws", "headers": map[string]any{"Host": "example.com"}},
					},
					map[string]any{
						"type": "vless", "tag": "vless-grpc", "server": "198.51.100.3", "server_port": 443,
						"uuid":      "11111111-1111-1111-1111-111111111111",
						"tls":       map[string]any{"enabled": true, "server_name": "example.com"},
						"transport": map[string]any{"type": "grpc", "service_name": "grpc"},
					},
					map[string]any{
						"type": "vmess", "tag": "vmess-1", "server": "198.51.100.4", "server_port": 443,
						"uuid": "11111111-1111-1111-1111-111111111111", "security": "auto", "alter_id": 0,
					},
					map[string]any{
						"type": "shadowsocks", "tag": "ss-1", "server": "198.51.100.5", "server_port": 8388,
						"method": "aes-256-gcm", "password": "secret-password",
					},
					map[string]any{
						"type": "trojan", "tag": "trojan-1", "server": "198.51.100.6", "server_port": 443,
						"password": "trojan-password",
						"tls":      map[string]any{"enabled": true, "server_name": "example.com"},
					},
					map[string]any{
						"type": "hysteria2", "tag": "hy2-1", "server": "198.51.100.7", "server_port": 443,
						"password": "hy2-password",
						"tls":      map[string]any{"enabled": true, "server_name": "example.com"},
					},
					map[string]any{
						"type": "tuic", "tag": "tuic-1", "server": "198.51.100.8", "server_port": 443,
						"uuid": "11111111-1111-1111-1111-111111111111", "password": "tuic-password",
						"congestion_control": "bbr",
						"tls":                map[string]any{"enabled": true, "server_name": "example.com", "alpn": []string{"h3"}},
					},
					map[string]any{
						"type": "anytls", "tag": "anytls-1", "server": "198.51.100.9", "server_port": 443,
						"password": "anytls-password",
						"tls":      map[string]any{"enabled": true, "server_name": "example.com"},
					},
					map[string]any{
						"type": "socks", "tag": "socks-1", "server": "127.0.0.1", "server_port": 1080,
					},
					map[string]any{
						"type": "http", "tag": "http-1", "server": "127.0.0.1", "server_port": 8080,
					},
					map[string]any{
						"type": "ssh", "tag": "ssh-1", "server": "198.51.100.10", "server_port": 22,
						"user": "alice", "password": "pw",
					},
					map[string]any{
						"type": "urltest", "tag": "auto-urltest",
						"outbounds":                   []string{"proxy", "ss-1", "trojan-1"},
						"url":                         "https://www.gstatic.com/generate_204",
						"interval":                    "3m",
						"tolerance":                   50,
						"idle_timeout":                "30m",
						"interrupt_exist_connections": false,
					},
				},
				"endpoints": []any{
					map[string]any{
						"type":        "wireguard",
						"tag":         "wg-1",
						"address":     []string{"172.16.0.2/32"},
						"private_key": "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=",
						"peers": []any{
							map[string]any{
								"address":    "162.159.192.1",
								"port":       2408,
								"public_key": "bmXOC+F1FxEMF9dyiK2H5/1SUtzH0JuVo51h2wPfgyo=",
							},
						},
					},
				},
				"route": map[string]any{
					"default_domain_resolver": map[string]any{"server": "dns-direct"},
					"find_process":            true,
					"rule_set": []any{
						map[string]any{
							"type": "inline", "tag": "private-ranges",
							"rules": []any{map[string]any{"ip_cidr": []string{"10.0.0.0/8", "192.168.0.0/16"}}},
						},
					},
					"rules": []any{
						map[string]any{"action": "sniff"},
						map[string]any{"protocol": "dns", "action": "hijack-dns"},
						map[string]any{"rule_set": []string{"private-ranges"}, "action": "route", "outbound": "direct"},
					},
					"final": "proxy",
				},
				"experimental": map[string]any{
					"clash_api":  map[string]any{"external_controller": "127.0.0.1:0"},
					"cache_file": map[string]any{"enabled": false},
				},
				"services": []any{
					map[string]any{"type": "api", "listen": "127.0.0.1", "listen_port": 0},
				},
			},
		},
		{
			name: "tun_inbound_config_schema",
			cfg: map[string]any{
				"log": map[string]any{"level": "warn", "disabled": true},
				"inbounds": []any{
					map[string]any{
						"type": "tun", "tag": "tun-in", "interface_name": "ownbox-tun",
						"address":               []string{"172.19.0.1/30"},
						"mtu":                   1500,
						"auto_route":            true,
						"strict_route":          true,
						"route_exclude_address": []string{"127.0.0.0/8", "255.255.255.255/32"},
					},
				},
				"outbounds": []any{map[string]any{"type": "direct", "tag": "direct"}},
				"route":     map[string]any{"final": "direct", "auto_detect_interface": true},
			},
		},
	}

	for _, tc := range validConfigs {
		t.Run(tc.name, func(t *testing.T) {
			raw, err := json.Marshal(tc.cfg)
			if err != nil {
				t.Fatalf("marshal config: %v", err)
			}
			if err := boxmain.Check(raw); err != nil {
				t.Fatalf("official sing-box v1.15.0-beta.8 rejected %s: %v", tc.name, err)
			}
		})
	}

	// Ensure fork-only types/fields are strictly rejected as expected (confirming we're truly on official sing-box).
	rejected := []struct {
		name string
		cfg  string
	}{
		{"fork_auto_selector_type", `{"outbounds":[{"type":"auto-selector","tag":"a","outbounds":["direct"]},{"type":"direct","tag":"direct"}]}`},
		{"fork_underlying_dns", `{"dns":{"servers":[{"tag":"u","type":"underlying"}]},"outbounds":[{"type":"direct","tag":"direct"}]}`},
		{"fork_amnezia_wg", `{"endpoints":[{"type":"wireguard","tag":"w","address":["10.0.0.2/32"],"private_key":"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=","amnezia_wg":{"jc":4},"peers":[{"address":"1.1.1.1","port":2408,"public_key":"bmXOC+F1FxEMF9dyiK2H5/1SUtzH0JuVo51h2wPfgyo="}]}],"outbounds":[{"type":"direct","tag":"direct"}]}`},
	}
	for _, tc := range rejected {
		t.Run("reject_"+tc.name, func(t *testing.T) {
			if err := boxmain.Check([]byte(tc.cfg)); err == nil {
				t.Fatalf("expected official sing-box to reject %s, but it succeeded", tc.name)
			}
		})
	}
}

func TestOfficialSingBoxEndToEndForwardingAndRPC(t *testing.T) {
	// 1. Local HTTP echo target
	echo := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/plain")
		_, _ = fmt.Fprintf(w, "ownbox-ok:%s", r.URL.Path)
	}))
	defer echo.Close()
	echoURL, err := url.Parse(echo.URL)
	if err != nil {
		t.Fatalf("parse echo url: %v", err)
	}

	// 2. Real upstream sing-box SOCKS server
	upstreamPort := freeTCPPort(t)
	upstreamCfg, _ := json.Marshal(map[string]any{
		"log": map[string]any{"level": "error", "disabled": true},
		"inbounds": []any{
			map[string]any{"type": "socks", "tag": "socks-in", "listen": "127.0.0.1", "listen_port": upstreamPort},
		},
		"outbounds": []any{map[string]any{"type": "direct", "tag": "direct"}},
		"route":     map[string]any{"final": "direct"},
	})
	upstreamBox, upstreamCancel, err := boxmain.Create(upstreamCfg, nil)
	if err != nil {
		t.Fatalf("start upstream sing-box socks server: %v", err)
	}
	defer upstreamBox.CloseWithTimeout(upstreamCancel, 2*time.Second, func(...any) {}, true)

	// 3. Client config matching OwnBox's generated structure (mixed inbound + urltest + direct + socks upstream + reject + trafficcontrol API)
	clientPort := freeTCPPort(t)
	clientCfgMap := map[string]any{
		"log": map[string]any{"level": "warn", "disabled": true},
		"inbounds": []any{
			map[string]any{"type": "mixed", "tag": "mixed-in", "listen": "127.0.0.1", "listen_port": clientPort},
		},
		"outbounds": []any{
			map[string]any{"type": "direct", "tag": "direct"},
			map[string]any{"type": "socks", "tag": "upstream-socks", "server": "127.0.0.1", "server_port": upstreamPort},
			map[string]any{
				"type": "urltest", "tag": "auto-group",
				"outbounds": []string{"upstream-socks"},
				"url":       echo.URL + "/generate_204",
				"interval":  "1m",
				"tolerance": 50,
			},
		},
		"route": map[string]any{
			"rules": []any{
				map[string]any{"action": "sniff"},
				map[string]any{"domain": []string{"blocked.invalid"}, "action": "reject"},
				map[string]any{"domain": []string{"proxy.test"}, "action": "route", "outbound": "auto-group"},
			},
			"final": "upstream-socks",
		},
		"services": []any{
			map[string]any{"type": "api", "listen": "127.0.0.1", "listen_port": 0},
		},
	}
	clientCfgBytes, _ := json.Marshal(clientCfgMap)

	// 4. Spin up real OwnBox RPC server over an in-memory framed pipe (same wire protocol as Windows named pipe IPC)
	clientConn, serverConn := net.Pipe()
	defer clientConn.Close()
	go Serve(serverConn, false)

	ctx, cancel := context.WithTimeout(context.Background(), 20*time.Second)
	defer cancel()
	rpcClient := &framedRPCClient{conn: clientConn}

	// CheckConfig RPC rejects NeedXray in pure official sing-box mode
	var xrayCheckResp gen.ErrorResp
	rpcClient.call(t, "CheckConfig", &gen.LoadConfigReq{CoreConfig: To(string(clientCfgBytes)), NeedXray: To(true)}, &xrayCheckResp)
	if !strings.Contains(xrayCheckResp.GetError(), "Xray core is not supported") {
		t.Fatalf("expected CheckConfig NeedXray rejection, got: %q", xrayCheckResp.GetError())
	}

	// Start RPC rejects NeedXray in pure official sing-box mode
	var xrayStartResp gen.ErrorResp
	rpcClient.call(t, "Start", &gen.LoadConfigReq{CoreConfig: To(string(clientCfgBytes)), NeedXray: To(true)}, &xrayStartResp)
	if !strings.Contains(xrayStartResp.GetError(), "Xray core is not supported") {
		t.Fatalf("expected Start NeedXray rejection, got: %q", xrayStartResp.GetError())
	}

	// CheckConfig RPC
	var checkResp gen.ErrorResp
	rpcClient.call(t, "CheckConfig", &gen.LoadConfigReq{CoreConfig: To(string(clientCfgBytes))}, &checkResp)
	if checkResp.GetError() != "" {
		t.Fatalf("CheckConfig failed: %q", checkResp.GetError())
	}

	// Start RPC
	var startResp gen.ErrorResp
	rpcClient.call(t, "Start", &gen.LoadConfigReq{
		CoreConfig:       To(string(clientCfgBytes)),
		NeedExtraProcess: To(false),
		NeedXray:         To(false),
	}, &startResp)
	if startResp.GetError() != "" {
		t.Fatalf("Start failed: %q", startResp.GetError())
	}
	defer func() {
		var tmp gen.ErrorResp
		rpcClient.call(t, "Stop", &gen.EmptyReq{}, &tmp)
	}()

	// HTTP proxy forwarding through mixed-in -> upstream-socks -> echo server
	proxyURL, _ := url.Parse(fmt.Sprintf("http://127.0.0.1:%d", clientPort))
	httpClient := &http.Client{
		Transport: &http.Transport{Proxy: http.ProxyURL(proxyURL)},
		Timeout:   5 * time.Second,
	}
	resp, err := httpClient.Get(echo.URL + "/sim-http")
	if err != nil {
		t.Fatalf("HTTP proxy request failed: %v", err)
	}
	body, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if resp.StatusCode != http.StatusOK || string(body) != "ownbox-ok:/sim-http" {
		t.Fatalf("unexpected HTTP proxy response: status=%d body=%q", resp.StatusCode, string(body))
	}

	// Blocked domain must be rejected by route rule
	blockedResp, blockedErr := httpClient.Get("http://blocked.invalid/test")
	if blockedErr == nil {
		blockedResp.Body.Close()
		if blockedResp.StatusCode == http.StatusOK {
			t.Fatalf("expected blocked.invalid to be rejected, got 200 OK")
		}
	}

	// Give trafficcontrol closed event drain a brief moment
	time.Sleep(150 * time.Millisecond)

	// QueryStats RPC must report non-zero traffic bytes
	var statsResp gen.QueryStatsResp
	rpcClient.call(t, "QueryStats", &gen.EmptyReq{}, &statsResp)
	var totalUp, totalDown int64
	for _, v := range statsResp.GetUps() {
		totalUp += v
	}
	for _, v := range statsResp.GetDowns() {
		totalDown += v
	}
	if totalUp <= 0 || totalDown <= 0 {
		t.Fatalf("expected non-zero traffic stats deltas, got ups=%v downs=%v", statsResp.GetUps(), statsResp.GetDowns())
	}

	// QueryConnections RPC should capture the recently closed connection
	var connResp gen.QueryConnectionsResp
	rpcClient.call(t, "QueryConnections", &gen.QueryConnectionsReq{}, &connResp)
	if len(connResp.GetClosed()) == 0 {
		t.Fatalf("expected closed connection history to capture completed request")
	}

	// QueryConnectionCount RPC
	var countResp gen.QueryConnectionCountResp
	rpcClient.call(t, "QueryConnectionCount", &gen.EmptyReq{}, &countResp)

	// QueryAutoSelectors & AutoSelectorAction RPC (urltest adaptation)
	var autoResp gen.QueryAutoSelectorsResponse
	rpcClient.call(t, "QueryAutoSelectors", &gen.EmptyReq{}, &autoResp)
	if len(autoResp.GetGroups()) == 0 {
		t.Fatalf("QueryAutoSelectors returned 0 groups")
	}
	if autoResp.GetGroups()[0].GetTag() != "auto-group" || autoResp.GetGroups()[0].GetStrategy() != "urltest" {
		t.Fatalf("unexpected auto selector group: %+v", autoResp.GetGroups()[0])
	}
	var recheckResp gen.ErrorResp
	rpcClient.call(t, "AutoSelectorAction", &gen.AutoSelectorActionRequest{
		Tag:    To("auto-group"),
		Action: To("recheck"),
	}, &recheckResp)
	if recheckResp.GetError() != "" {
		t.Fatalf("AutoSelectorAction recheck failed: %q", recheckResp.GetError())
	}

	// TestRoute RPC
	var rtRPC gen.TestRouteResponse
	rpcClient.call(t, "TestRoute", &gen.TestRouteRequest{Domain: To("proxy.test"), Port: To(int32(443)), Network: To("tcp")}, &rtRPC)
	if rtRPC.GetError() != "" || rtRPC.GetOutbound() != "auto-group" {
		t.Fatalf("TestRoute RPC proxy.test unexpected: %+v", &rtRPC)
	}

	// Direct package checks on live box: routetest, autoselect, trafficcontrol, rulesets
	box := currentBox()
	if box == nil {
		t.Fatal("currentBox() returned nil while running")
	}
	if tm := service.PtrFromContext[trafficcontrol.Manager](box.Context()); tm == nil {
		t.Fatal("trafficcontrol.Manager missing from running box")
	}
	if groups := autoselect.Of(box.Outbound()); len(groups) != 1 {
		t.Fatalf("autoselect.Of expected 1 group, got %d", len(groups))
	}
	rtEnv := routetest.Running(box, connRules.routeRules(box))
	qBlocked, err := routetest.Parse(routetest.Request{Domain: "blocked.invalid", Port: 80, Network: "tcp"})
	if err != nil {
		t.Fatalf("routetest.Parse blocked: %v", err)
	}
	rtRes := rtEnv.Test(ctx, qBlocked)
	if rtRes.Error != "" || rtRes.Action != "reject" {
		t.Fatalf("routetest blocked.invalid expected reject: res=%+v", rtRes)
	}
	qProxy, err := routetest.Parse(routetest.Request{Domain: "proxy.test", Port: 443, Network: "tcp"})
	if err != nil {
		t.Fatalf("routetest.Parse proxy: %v", err)
	}
	rtProxy := rtEnv.Test(ctx, qProxy)
	if rtProxy.Error != "" || rtProxy.Outbound != "auto-group" {
		t.Fatalf("routetest proxy.test expected auto-group: res=%+v", rtProxy)
	}

	// Direct SOCKS5 handshake & forwarding verification against mixed-in
	if err := socks5Fetch(fmt.Sprintf("127.0.0.1:%d", clientPort), echoURL.Host, "/sim-socks5"); err != nil {
		t.Fatalf("SOCKS5 request via mixed-in failed: %v", err)
	}

	// RuleSets registration/update path must never panic
	rulesets.Register(box.Context(), []option.RuleSet{})
	if _, errText := rulesets.UpdateAllWithContext(ctx, box.Context(), box.Router()); errText != "" {
		t.Fatalf("UpdateAllWithContext unexpected error: %s", errText)
	}
}

func socks5Fetch(proxyAddr, targetHostPort, path string) error {
	host, portStr, err := net.SplitHostPort(targetHostPort)
	if err != nil {
		return err
	}
	var port int
	fmt.Sscanf(portStr, "%d", &port)
	conn, err := net.DialTimeout("tcp", proxyAddr, 3*time.Second)
	if err != nil {
		return err
	}
	defer conn.Close()
	_ = conn.SetDeadline(time.Now().Add(5 * time.Second))
	// Greeting: VER=5, NMETHODS=1, NOAUTH=0
	if _, err := conn.Write([]byte{0x05, 0x01, 0x00}); err != nil {
		return err
	}
	rep := make([]byte, 2)
	if _, err := io.ReadFull(conn, rep); err != nil || rep[0] != 0x05 || rep[1] != 0x00 {
		return fmt.Errorf("socks5 greeting failed: %v %v", rep, err)
	}
	// CONNECT IPv4/domain
	ip := net.ParseIP(host).To4()
	req := []byte{0x05, 0x01, 0x00}
	if ip != nil {
		req = append(req, 0x01)
		req = append(req, ip...)
	} else {
		req = append(req, 0x03, byte(len(host)))
		req = append(req, host...)
	}
	req = append(req, byte(port>>8), byte(port&0xff))
	if _, err := conn.Write(req); err != nil {
		return err
	}
	hdr := make([]byte, 10)
	if _, err := io.ReadFull(conn, hdr); err != nil || hdr[1] != 0x00 {
		return fmt.Errorf("socks5 connect failed: %v %v", hdr, err)
	}
	_, err = fmt.Fprintf(conn, "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", path, targetHostPort)
	if err != nil {
		return err
	}
	raw, err := io.ReadAll(bufio.NewReader(conn))
	if err != nil {
		return err
	}
	if !strings.Contains(string(raw), "ownbox-ok:"+path) {
		return fmt.Errorf("unexpected socks5 body: %q", string(raw))
	}
	return nil
}
