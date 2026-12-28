// Local test data only, no Android app or account required.
// java -cp kryo-5.2.1.jar MobileFixture.java <output-directory> <loopback-port>
import com.esotericsoftware.kryo.io.ByteBufferOutput;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

class MobileFixture {
    static ByteBufferOutput buf() { return new ByteBufferOutput(512, -1); }
    static String parcel(String key, int type, byte[] bytes) {
        ByteBuffer b = ByteBuffer.allocate(bytes.length + 1024).order(ByteOrder.LITTLE_ENDIAN);
        if (key != null) {
            b.putInt(key.length()).put(key.getBytes(StandardCharsets.UTF_16LE)).putShort((short)0);
            b.position((b.position()+3)&~3);
            b.putInt(type);
        }
        b.putInt(bytes.length).put(bytes);
        return "\"" + Base64.getUrlEncoder().withoutPadding().encodeToString(Arrays.copyOf(b.array(),(b.position()+3)&~3)) + "\"";
    }
    static String encode(ByteBufferOutput b) { return parcel(null, 0, b.toBytes()); }
    static String group(int id, String name, String url) {
        var b = buf();
        b.writeInt(1); b.writeLong(id); b.writeLong(id);
        b.writeBoolean(false); b.writeString(name); b.writeInt(url == null ? 0 : 1);
        if (url != null) {
            b.writeInt(5); b.writeInt(0); b.writeString(url);
            b.writeBoolean(false); b.writeBoolean(true); b.writeBoolean(false);
            b.writeString("OwnBox-fixture"); b.writeBoolean(true); b.writeInt(360); b.writeInt(0);
            b.writeString(""); b.writeInt(0); b.writeString(""); b.writeString("");
            b.writeBoolean(false); b.writeBoolean(false);
        }
        b.writeInt(0); b.writeBoolean(false); b.writeLong(0); b.writeLong(0);
        return encode(b);
    }
    static void mux(ByteBufferOutput b) {
        b.writeBoolean(false); b.writeBoolean(false);
        for(int i: new int[]{0,8,0,4,2}) b.writeInt(i);
        b.writeBoolean(false); b.writeInt(0); b.writeInt(0);
    }
    static String node(int id, int gid, int type, String name) {
        var b = buf();
        b.writeInt(1); b.writeLong(id); b.writeLong(gid); b.writeInt(type); b.writeLong(id);
        b.writeLong(0); b.writeLong(0); b.writeInt(0); b.writeInt(0);
        b.writeString("fixture-"+id); b.writeString(null); b.writeString("");
        b.writeLong(0); b.writeLong(0);
        var a = buf();
        if (type == 6 || type == 1) a.writeInt(type == 6 ? 2 : 0);
        a.writeInt(switch(type) {case 1, 4, 6 -> 13; case 2 -> 5; case 15 -> 9; default -> 2;});
        a.writeString("127.0.0.1"); a.writeInt(type==0 ? 19099 : 18000+id);
        String uuid = "f5b19273-c723-42b2-bac4-012345678901";
        switch(type) {
            case 0 -> { a.writeInt(2); a.writeString(""); a.writeString(""); a.writeBoolean(false); }
            case 2 -> {
                a.writeString("aes-128-gcm"); a.writeString("test"); a.writeString("");
                a.writeBoolean(false); mux(a);
            }
            case 4, 6, 1 -> {
                a.writeString(uuid); a.writeString(id == 5 ? "auto" : ""); a.writeString("");
                if(type==4) a.writeInt(id == 5 ? 0 : -1);
                a.writeString(type==4 ? "ws" : "tcp");
                if(type==4) {
                    a.writeString("test.invalid"); a.writeString("/test"); a.writeInt(0); a.writeString("");
                }
                a.writeString("tls"); a.writeString("test.invalid"); a.writeString("h2,http/1.1");
                a.writeString(""); a.writeBoolean(false); a.writeString("chrome"); a.writeString(""); a.writeString("");
                a.writeBoolean(false); a.writeString(""); a.writeString(""); a.writeInt(0);
                mux(a); a.writeInt(-1);
                if(type==1) a.writeString("test");
                if(type!=4) a.writeString("demo");
            }
            case 22 -> {
                a.writeString("demo"); a.writeString("test.invalid"); a.writeString(""); a.writeString("");
                a.writeString("chrome"); a.writeBoolean(false);
                for (int i=0; i<5; i++) a.writeString("");
            }
            case 15 -> {
                a.writeInt(2); a.writeInt(2); a.writeString("demo"); a.writeInt(0);
                a.writeString(""); a.writeString("test.invalid"); a.writeString("h3");
                a.writeInt(10); a.writeInt(30); a.writeBoolean(false); a.writeString("");
                a.writeInt(0); a.writeInt(0); a.writeBoolean(false); a.writeInt(30);
                a.writeString(""); a.writeString("salamander"); a.writeString("");
            }
            case 20 -> {
                a.writeString("demo"); a.writeString(""); a.writeString("native"); a.writeString("bbr");
                a.writeString("h3"); a.writeBoolean(false); a.writeBoolean(false); a.writeInt(1400);
                a.writeString("test.invalid"); a.writeBoolean(false); a.writeBoolean(false);
                a.writeString(""); a.writeInt(5); a.writeString(uuid);
            }
        }
        a.writeInt(1); a.writeString(name); a.writeString(""); a.writeString("");
        byte[] payload = a.toBytes();
        b.writeVarInt(payload.length,true); b.writeBytes(payload); b.writeBoolean(false);
        return encode(b);
    }
    static String setting(String key, Object value) {
        return value instanceof Boolean flag ? parcel(key,1,new byte[]{(byte)(flag ? 1:0)})
            : parcel(key,5,value.toString().getBytes(StandardCharsets.UTF_8));
    }
    static String rule(int i, String name, int target, String domain, boolean on) {
        return "{\"id\":"+i+",\"name\":\""+name+"\",\"userOrder\":"+i+",\"enabled\":"+on+
            ",\"domains\":\""+domain+"\",\"ip\":\"\",\"port\":\"\",\"sourcePort\":\"\",\"network\":\"\",\"source\":\"\","+
            "\"protocol\":\"\",\"ruleset\":\"\",\"outbound\":"+target+",\"config\":\"\",\"packages\":[]}";
    }
    public static void main(String[] args) throws Exception {
        Path dir = Files.createDirectories(Path.of(args[0]));
        String url = "http://127.0.0.1:"+args[1]+"/subscription";
        byte[] json = ("{\"version\":1,\"groups\":[" + group(2,"手机订阅",url)+","+group(1,"随身线路",null)+
            "],\"profiles\":["+String.join(",", node(1,1,0,"本地连接验证"),node(2,2,2,"订阅测试 SS"),
              node(3,1,1,"HTTP"),node(4,1,4,"VLESS · WS"),node(5,1,4,"VMess"),node(6,1,6,"Trojan"),
              node(7,1,22,"AnyTLS · 𠮷"),node(8,1,15,"Hysteria 2"),node(9,1,20,"TUIC"))+
            "],\"rules\":["+String.join(",",rule(4,"备用策略",1,"domain:lab.invalid",false),
              rule(1,"国内直连",-1,"domain:example.cn",true),rule(2,"广告拦截",-2,"keyword:ads",true),
              rule(3,"默认代理",0,"full:example.com",true))+
            "],\"settings\":["+String.join(",",setting("remoteDns","https://1.1.1.1/dns-query"),
              setting("directDns","223.5.5.5"),setting("enableDnsRouting",true),setting("enableFakeDns",true),
              setting("ipv6Mode","0"),setting("bypassLanInCore",true),setting("theme","pink"))+"]}")
            .getBytes(StandardCharsets.UTF_8);
        Files.write(dir.resolve("OwnBox_backup.json"),json);
        try (var zip = new ZipOutputStream(Files.newOutputStream(dir.resolve("OwnBox_backup.zip")))) {
            zip.setLevel(9);
            zip.putNextEntry(new ZipEntry("OwnBox_backup.json"));
            zip.write(json);
            zip.closeEntry();
        }
        if (args.length > 2) {
            StringJoiner profiles = new StringJoiner(",");
            for (int i=1;i<=1000;i++) profiles.add(node(i,1,0,"Loopback-"+i));
            Files.writeString(dir.resolve("large.json"),"{\"version\":1,\"groups\":["+group(1,"压力测试",null)+
                "],\"profiles\":["+profiles+"]}");
        }
        Files.writeString(dir.resolve("unsupported.txt"), node(99,1,900,"Unknown"));
    }
}
