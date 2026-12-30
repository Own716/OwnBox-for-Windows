#include "include/database/MobileBackup.h"
#include "include/database/DatabaseManager.h"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/database/RoutesRepo.h"
#include "include/configs/ParseDiagnostics.h"
#include "include/configs/common/Protocols.h"

#include <QJsonDocument>
#include <QRegularExpression>
#include <QtEndian>
#include <algorithm>
#include <limits>
#include <zlib.h>

namespace Configs {
namespace {
struct Invalid {};
struct Unsupported {};
void check(bool valid) { if (!valid) throw Invalid{}; }
void supported(bool valid) { if (!valid) throw Unsupported{}; }

// Android wraps a Kryo 5 ByteBufferOutput payload in Parcel.writeByteArray.
// Parcel fields have four-byte alignment. The nested Kryo stream has none.
class Reader {
    QByteArrayView rest;
public:
    explicit Reader(QByteArrayView data) : rest(data) {}
    QByteArrayView take(int n) {
        check(n >= 0 && n <= rest.size());
        auto result = rest.first(n);
        rest = rest.sliced(n);
        return result;
    }
    void end() const { check(rest.isEmpty()); }
    quint8 byte() { return quint8(take(1).front()); }
    bool flag() { const auto b = byte(); check(b <= 1); return b != 0; }
    int number() { return qFromLittleEndian<qint32>(take(4).data()); }
    qint64 id() { return qFromLittleEndian<qint64>(take(8).data()); }
    int size(int n = 0, int shift = 0) {
        for (; shift <= 21; shift += 7) {
            const int b = byte();
            n |= (b & 127) << shift;
            if (!(b & 128)) return n;
        }
        throw Invalid{};
    }
    QString string() {
        constexpr int limit = 1024 * 1024;
        int b = byte();
        QString result;
        if (!(b & 128)) { // ASCII, final byte has its top bit set
            while (!(b & 128)) {
                check(result.size() < limit);
                result += QChar(b);
                b = byte();
            }
            result += QChar(b & 127);
            return result;
        }
        const int n = ((b & 64) ? size(b & 63, 6) : b & 63) - 1;
        if (n <= 0) return {};
        check(n <= limit && n <= rest.size());
        result.reserve(n);
        // Kryo counts UTF-16 units, including both halves of supplementary characters.
        for (int i = 0; i < n; ++i) {
            int c = byte();
            if (c >= 128) {
                check(c >= 194 && c <= 239);
                const int more = c >= 224 ? 2 : 1;
                c &= more == 2 ? 15 : 31;
                for (int j = 0; j < more; ++j) {
                    const int tail = byte();
                    check((tail & 192) == 128);
                    c = (c << 6) | (tail & 63);
                }
                check(more == 1 || c >= 2048);
            }
            result += QChar(c);
        }
        check(result.isValidUtf16());
        return result;
    }
    QByteArrayView parcelArray() {
        const int n = number();
        const auto v = take(n);
        take((4 - n % 4) % 4);
        end();
        return v;
    }
    QString parcelKey() {
        const int n = number();
        check(n > 0 && n <= 4096);
        QString result(n, Qt::Uninitialized);
        qFromLittleEndian<quint16>(take(2 * n).data(), n, result.data());
        check(qFromLittleEndian<quint16>(take(2).data()) == 0);
        if (!(n % 2)) take(2);
        return result;
    }
};

QByteArray decode(const QJsonValue &value) {
    check(value.isString());
    const auto encoded = value.toString().toLatin1();
    const auto alphabet = encoded.contains('/') || encoded.contains('+')
                        ? QByteArray::Base64Encoding : QByteArray::Base64UrlEncoding;
    const auto data = QByteArray::fromBase64Encoding(encoded, alphabet | QByteArray::AbortOnBase64DecodingErrors);
    check(bool(data) && !data.decoded.isEmpty());
    return data.decoded;
}

// ZipOutputStream writes the sizes in a descriptor. Use the central directory,
// accept only a single JSON entry and never materialize archive paths on disk.
QByteArray unpack(const QByteArray &bytes) {
    check(!bytes.isEmpty() && bytes.size() <= MobileBackup::MaxBytes);
    if (!bytes.startsWith("PK")) return bytes;
    const auto u16 = [&](qint64 i) {
        check(i >= 0 && i <= bytes.size()-2);
        return qFromLittleEndian<quint16>(bytes.constData()+i);
    };
    const auto u32 = [&](qint64 i) {
        check(i >= 0 && i <= bytes.size()-4);
        return qint64(qFromLittleEndian<quint32>(bytes.constData()+i));
    };
    const auto e = bytes.size() - 22;
    check(u32(e) == 0x06054b50 && !u32(e+4) && u16(e+8) == 1 && u16(e+10) == 1 && !u16(e+20));
    const auto c = u32(e+16);
    check(c + u32(e+12) == e && u32(c) == 0x02014b50 && u32(c+42) == 0);
    const auto len = u16(c+28);
    check(c+46+len+u16(c+30)+u16(c+32) == e);
    const auto name = bytes.mid(c+46, len);
    check(name.right(5).toLower() == ".json" && !name.contains('/') && !name.contains('\\') && !name.contains('\0'));
    const auto method = u16(c+10);
    const auto compressed = u32(c+20), size = u32(c+24);
    check(!(u16(c+8) & ~0x80e) && size > 0 && size <= MobileBackup::MaxBytes);
    check(u32(0) == 0x04034b50 && u16(6) == u16(c+8) && u16(8) == method && u16(26) == len);
    check(bytes.mid(30, len) == name);
    const qint64 start = 30 + len + u16(28);
    check(start + compressed <= c && compressed > 0);
    qint64 sizes = 14;
    if (u16(6) & 8) {
        sizes = start + compressed;
        if (u32(sizes) == 0x08074b50) sizes += 4;
        check(sizes + 12 == c);
    } else check(start + compressed == c);
    check(u32(sizes) == u32(c+16) && u32(sizes+4) == compressed && u32(sizes+8) == size);
    QByteArray json(size, Qt::Uninitialized);
    if (method == 0) {
        check(compressed == size);
        json = bytes.mid(start, size);
    } else {
        check(method == 8);
        z_stream stream{};
        stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(bytes.constData()+start));
        stream.avail_in = uInt(compressed);
        stream.next_out = reinterpret_cast<Bytef *>(json.data());
        stream.avail_out = uInt(size);
        check(inflateInit2(&stream, -MAX_WBITS) == Z_OK);
        const int code = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);
        check(code == Z_STREAM_END && !stream.avail_in && stream.total_out == size);
    }
    check(crc32(0, reinterpret_cast<const Bytef *>(json.constData()), uInt(size)) == u32(c+16));
    return json;
}

QStringList parts(const QString &value) {
    QStringList result;
    static const QRegularExpression split("[,\\r\\n]");
    for (auto s : value.split(split, Qt::SkipEmptyParts)) {
        s = s.trimmed();
        if (!s.isEmpty()) result.append(s);
    }
    return result;
}
bool emptyJson(const QString &s) { return s.trimmed().isEmpty() || s.trimmed() == "{}"; }

void mux(Reader &r, QJsonObject &o) {
    const bool enabled = r.flag(), padding = r.flag();
    const int type = r.number(), streams = r.number(), mode = r.number();
    const int connections = r.number(), minimum = r.number();
    const bool brutal = r.flag();
    const int up = r.number(), down = r.number();
    if (!enabled) return;
    supported(type >= 0 && type <= 2 && (mode == 0 || mode == 1));
    QJsonObject m{{"enabled", true}, {"padding", padding},
                  {"protocol", type == 1 ? "smux" : type == 2 ? "yamux" : "h2mux"}};
    if (mode == 1) {
        m["max_connections"] = connections;
        m["min_streams"] = minimum;
    } else m["max_streams"] = streams;
    if (brutal) m["brutal"] = QJsonObject{{"enabled", true}, {"up_mbps", up}, {"down_mbps", down}};
    o["multiplex"] = m;
}

QJsonObject tls(const QString &sni, const QString &alpn, bool insecure, const QString &fp = {},
                const QString &key = {}, const QString &shortId = {}) {
    QJsonObject t{{"enabled", true}, {"insecure", insecure}};
    if (!sni.isEmpty()) t["server_name"] = sni;
    if (!alpn.isEmpty()) t["alpn"] = QJsonArray::fromStringList(parts(alpn));
    if (!fp.isEmpty() && fp != "none") t["utls"] = QJsonObject{{"enabled", true}, {"fingerprint", fp}};
    if (!key.isEmpty()) t["reality"] = QJsonObject{{"enabled", true}, {"public_key", key}, {"short_id", shortId}};
    return t;
}

void standard(Reader &r, int type, int version, QJsonObject &o) {
    supported(version >= 11 && version <= 13);
    const auto uuid = r.string(), encryption = r.string(), vlessEncryption = r.string();
    const int alter = type == 4 ? r.number() : 0;
    const bool vless = alter == -1;
    if (type == 4) {
        o["uuid"] = uuid;
        supported(!uuid.isEmpty());
        o["type"] = vless ? "vless" : "vmess";
        if (vless) {
            supported(vlessEncryption.isEmpty() || vlessEncryption == "none");
            if (!encryption.isEmpty() && encryption != "none") o["flow"] = encryption;
        } else {
            o["alter_id"] = alter;
            o["security"] = encryption.isEmpty() ? QStringLiteral("auto") : encryption;
        }
    }
    const auto transport = r.string();
    if (transport != "tcp" && !transport.isEmpty()) {
        QJsonObject t{{"type", transport}};
        if (transport == "grpc") t["service_name"] = r.string();
        else if (transport == "ws" || transport == "http" || transport == "httpupgrade") {
            const auto host = r.string();
            t["path"] = r.string();
            if (transport == "ws") {
                if (!host.isEmpty()) t["headers"] = QJsonObject{{"Host", host}};
                t["max_early_data"] = r.number();
                t["early_data_header_name"] = r.string();
            } else if (transport == "http") t["host"] = QJsonArray::fromStringList(parts(host));
            else t["host"] = host;
        } else supported(transport == "quic");
        supported(type != 1);
        o["transport"] = t;
    }
    const auto security = r.string();
    if (security == "tls" || security == "reality") {
        const auto sni = r.string(), alpn = r.string(), ca = r.string();
        const bool insecure = r.flag();
        const auto fp = r.string(), key = r.string(), shortId = r.string();
        supported(ca.isEmpty() && (security != "reality" || !key.isEmpty()));
        o["tls"] = tls(sni, alpn, insecure, fp, key, shortId);
    } else supported(security.isEmpty() || security == "none");
    supported(!r.flag()); // custom ECH cannot safely be downgraded
    r.string();
    r.string();
    const int packet = r.number();
    if (type == 4) {
        supported(packet >= 0 && packet <= 2);
        o["packet_encoding"] = packet == 0 ? "" : packet == 1 ? "packetaddr" : "xudp";
    }
    mux(r, o);
    if (version >= 13) supported(r.number() <= 0);
    if (type == 6) {
        o["type"] = "trojan";
        o["password"] = r.string();
    } else if (type == 1) {
        o["type"] = "http";
        o["username"] = r.string();
        o["password"] = r.string();
    }
}

// Build only a whitelist of fields. Never import arbitrary JSON, paths, plugins or commands.
std::shared_ptr<Profile> parseNode(int type, Reader r, bool &review) {
    if (type == 1) supported(r.number() == 0);
    if (type == 6) supported(r.number() == 2);
    const int version = r.number();
    const auto host = r.string().trimmed();
    const int port = r.number();
    supported(!host.isEmpty() && host.size() <= 1024 && !host.contains(QChar::Null) && port > 0 && port <= 65535);
    QJsonObject o{{"server", host}, {"server_port", port}};
    switch (type) {
    case 0: {
        supported(version == 2);
        const int proto = r.number();
        supported(proto >= 0 && proto <= 2);
        o["type"] = "socks";
        o["version"] = proto == 0 ? "4" : proto == 1 ? "4a" : "5";
        o["username"] = r.string();
        o["password"] = r.string();
        o["udp_over_tcp"] = r.flag();
        break;
    }
    case 2:
        supported(version == 5);
        o["type"] = "shadowsocks";
        o["method"] = r.string();
        o["password"] = r.string();
        supported(r.string().isEmpty());
        o["udp_over_tcp"] = r.flag();
        mux(r, o);
        break;
    case 1: case 4: case 6:
        standard(r, type, version, o);
        break;
    case 22: {
        supported(version == 2);
        o["type"] = "anytls";
        o["password"] = r.string();
        const auto sni = r.string(), alpn = r.string(), ca = r.string(), fp = r.string();
        const bool insecure = r.flag();
        supported(ca.isEmpty() && r.string().isEmpty());
        const auto key = r.string(), shortId = r.string();
        supported(r.string().isEmpty() && r.string().isEmpty());
        o["tls"] = tls(sni, alpn, insecure, fp, key, shortId);
        break;
    }
    case 15: {
        supported((version == 9 || version == 10) && r.number() == 2);
        o["type"] = "hysteria2";
        r.number();
        o["password"] = r.string();
        supported(r.number() == 0);
        const auto obfs = r.string(), sni = r.string(), alpn = r.string();
        o["up_mbps"] = r.number();
        o["down_mbps"] = r.number();
        o["tls"] = tls(sni, alpn, r.flag());
        supported(r.string().isEmpty());
        r.number(); r.number(); r.flag(); r.number();
        const auto ports = r.string(), algorithm = r.string();
        supported((ports.isEmpty() || ports == QString::number(port)) && r.string().isEmpty());
        if (!obfs.isEmpty()) {
            supported(algorithm.isEmpty() || algorithm == "salamander");
            o["obfs"] = QJsonObject{{"type", "salamander"}, {"password", obfs}};
        }
        break;
    }
    case 20: {
        supported(version == 2);
        o["type"] = "tuic";
        o["password"] = r.string();
        supported(r.string().isEmpty());
        o["udp_relay_mode"] = r.string();
        o["congestion_control"] = r.string();
        const auto alpn = r.string();
        const bool noSni = r.flag();
        o["zero_rtt_handshake"] = r.flag();
        r.number();
        const auto sni = r.string();
        r.flag();
        auto t = tls(sni, alpn, r.flag());
        t["disable_sni"] = noSni;
        o["tls"] = t;
        supported(emptyJson(r.string()) && r.number() == 5);
        o["uuid"] = r.string();
        break;
    }
    default: throw Unsupported{};
    }
    supported(r.number() == 1);
    const auto name = r.string().trimmed();
    supported(name.size() <= 1024 && !name.contains(QChar::Null));
    o["tag"] = name.isEmpty() ? host : name;
    supported(emptyJson(r.string()) && emptyJson(r.string()));
    if (type == 15 && version == 10) { r.number(); r.flag(); }
    r.end();
    const auto *protocol = Protocols::ForSingBox(o["type"].toString());
    supported(protocol != nullptr);
    auto p = ProfilesRepo::NewProfile(protocol->Id());
    ParseDiag::Scope scope;
    supported(p && p->outbound && p->outbound->ParseFromJson(o) && !scope.hasError());
    auto issues = scope.take();
    p->outbound->StripForeignState(issues);
    p->outbound->Validate(issues);
    supported(!Validation::HasError(issues));
    review = !issues.isEmpty() || o["tls"].toObject()["insecure"].toBool();
    p->name = p->outbound->name = o["tag"].toString();
    return p;
}

void addSet(RouteRule &r, QString entry) {
    if (entry.startsWith("geosite:") || entry.startsWith("geoip:")) entry.replace(':', '-');
    if (entry == "geoip-private") {
        r.ip_is_private = true;
        return;
    }
    supported(!rule_set_list_url(entry).isEmpty() || (entry.startsWith("https://") && is_rule_set_url(entry)));
    r.rule_set << entry;
}

void extraConditions(RouteRule &r, const QString &config) {
    if (emptyJson(config)) return;
    auto doc = QJsonDocument::fromJson(config.toUtf8());
    supported(doc.isObject());
    auto obj = doc.object();
    supported(!obj.contains("action") || obj["action"].isString());
    const auto action = obj.take("action").toString("route");
    supported(action == "route" || action == "reject");
    if (action == "reject") r.outboundID = blockID;
    auto list = [&](const char *key, QStringList &dest) {
        if (!obj.contains(key)) return;
        const auto value = obj.take(key);
        if (value.isString()) dest << parts(value.toString());
        else {
            supported(value.isArray());
            for (const auto &v : value.toArray()) {
                supported(v.isString() && !v.toString().trimmed().isEmpty());
                dest << v.toString().trimmed();
            }
        }
    };
    list("domain", r.domain);
    list("domain_suffix", r.domain_suffix);
    list("domain_keyword", r.domain_keyword);
    list("domain_regex", r.domain_regex);
    list("wifi_ssid", r.wifi_ssid);
    list("wifi_bssid", r.wifi_bssid);
    list("source_ip_cidr", r.source_ip_cidr);
    list("ip_cidr", r.ip_cidr);
    auto flag = [&](const char *key, bool &dest) {
        if (!obj.contains(key)) return;
        const auto value = obj.take(key);
        supported(value.isBool());
        dest = value.toBool();
    };
    flag("invert", r.invert);
    flag("ip_is_private", r.ip_is_private);
    flag("source_ip_is_private", r.source_ip_is_private);
    flag("no_drop", r.no_drop);
    if (obj.contains("method")) {
        supported(obj["method"].isString() && r.outboundID == blockID);
        r.rejectMethod = obj.take("method").toString();
    }
    if (obj.contains("ip_version")) r.ip_version = obj.take("ip_version").toVariant().toString();
    supported(obj.isEmpty());
}

std::shared_ptr<RouteRule> parseRule(const QJsonObject &o) {
    static const QSet<QString> keys{"id","name","userOrder","enabled","packages","config","domains","ip",
                                    "source","port","sourcePort","network","protocol","outbound","ruleset"};
    for (auto it = o.begin(); it != o.end(); ++it) supported(keys.contains(it.key()));
    supported(o["enabled"].isBool() && o["outbound"].isDouble());
    auto text = [&](const char *k) {
        supported(!o.contains(k) || o[k].isString());
        return o[k].toString();
    };
    auto p = std::make_shared<RouteRule>();
    auto &r = *p;
    r.name = text("name");
    r.disabled = !o["enabled"].toBool();
    const auto target = o["outbound"].toInteger(-3);
    supported(target >= -2);
    r.outboundID = target == -1 ? directID : target == -2 ? blockID : proxyID;
    extraConditions(r, text("config"));
    for (const auto &s : parts(text("domains"))) {
        if (s.startsWith("full:")) r.domain << s.mid(5);
        else if (s.startsWith("domain:")) r.domain_suffix << s.mid(7);
        else if (s.startsWith("keyword:")) r.domain_keyword << s.mid(8);
        else if (s.startsWith("regexp:")) r.domain_regex << s.mid(7);
        else if (s.startsWith("geosite:") || s.startsWith("geosite-")) addSet(r, s);
        else { supported(!s.contains(':')); r.domain_suffix << s; }
    }
    for (const auto &s : parts(text("ip"))) {
        if (s.startsWith("geoip:") || s.startsWith("geoip-")) addSet(r, s);
        else r.ip_cidr << s;
    }
    for (const auto &s : parts(text("ruleset"))) addSet(r, s);
    for (const auto &s : parts(text("port"))) (s.contains(':') ? r.port_range : r.port) << s;
    for (const auto &s : parts(text("sourcePort"))) (s.contains(':') ? r.source_port_range : r.source_port) << s;
    r.source_ip_cidr << parts(text("source"));
    r.network = text("network").trimmed();
    r.protocol = text("protocol").trimmed();
    if (r.outboundID == blockID) r.action = "reject";
    supported(r.has_match_conditions());
    for (const auto &issue : r.validate()) supported(issue.severity != Validation::Severity::Error);
    return p;
}

QString uniqueName(QSet<QString> &used, const QString &name) {
    QString result = name;
    for (int n = 2; used.contains(result); ++n) result = name + QString(" (%1)").arg(n);
    used.insert(result);
    return result;
}

template<class T> void sortByOrder(T &list) {
    std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.order < b.order; });
}
} // namespace

struct MobileBackup::Plan {
    struct Node {
        qint64 id, order;
        std::shared_ptr<Profile> value;
    };
    struct Section {
        qint64 id, order, front = 0, landing = 0;
        std::shared_ptr<Group> value = std::make_shared<Group>();
        QList<Node> nodes;
    };
    bool zh, started = false, ready = false, partial = false;
    QString error;
    QList<Section> groups;
    QHash<qint64, int> offsets;
    QHash<int, int> targets;
    std::shared_ptr<RouteProfile> route = std::make_shared<RouteProfile>();
    RouteDns dns = RouteDns::Global();
    int subscriptions = 0, ignored = 0, warningCount = 0;
    QStringList warnings, names;
    explicit Plan(bool chinese) : zh(chinese) {}

    QString t(const char *en, const char *cn) const { return QString::fromUtf8(zh ? cn : en); }
    void warn(const QString &s) {
        ++warningCount;
        if (warnings.size() < 60) warnings << s.left(200).simplified();
    }
    void readGroups(const QJsonArray &source, const QJsonArray &profiles) {
        QHash<qint64, int> index;
        QSet<QString> used;
        if (!source.isEmpty()) {
            auto q = dataManager->getDatabase().queryThrow("SELECT name FROM groups");
            while (q->executeStep()) used.insert(QString::fromStdString(q->getColumn(0).getString()));
        }
        for (const auto &item : source) {
            const auto bytes = decode(item);
            Reader r(Reader(bytes).parcelArray());
            const int version = r.number();
            check(version == 1 || version == 0);
            Section g{r.id(), r.id()};
            check(g.id > 0 && !index.contains(g.id));
            r.flag();
            auto name = r.string().trimmed();
            check(name.size() <= 1024);
            if (name.isEmpty()) name = t("Mobile profiles", "手机配置");
            g.value->name = uniqueName(used, name);
            if (name != g.value->name) warn(t("Duplicate renamed to %1", "同名分组已改为 %1").arg(g.value->name.simplified()));
            int type = r.number();
            check(type == 0 || type == 1);
            if (type == 1) {
                const int v = r.number();
                check(v >= 1 && v <= 6);
                r.number();
                const auto url = r.string().trimmed();
                QUrl parsed(url, QUrl::StrictMode);
                if (parsed.isValid() && !parsed.host().isEmpty() &&
                    (parsed.scheme() == "https" || parsed.scheme() == "http")) {
                    g.value->url = url;
                    ++subscriptions;
                } else warn(t("%1 · skipped unsupported subscription URL", "%1 · 已跳过不支持的订阅地址").arg(g.value->name));
                g.value->skip_auto_update = true;
                auto &options = g.value->sub_options;
                bool custom = r.flag();
                options.remove_duplicates = r.flag();
                custom |= r.flag();
                const auto ua = r.string();
                if (!ua.contains(QRegularExpression("[\\x00-\\x1f\\x7f]"))) options.user_agent = ua;
                else custom = true;
                r.flag(); r.number(); r.number();
                g.value->info = r.string();
                g.value->sub_info = ParseSubUserInfo(g.value->info);
                if (v >= 2) { r.number(); custom |= !r.string().isEmpty(); }
                if (v >= 3) custom |= !r.string().isEmpty();
                if (v >= 4) r.flag();
                if (v >= 5) options.keep_working = r.flag();
                if (v >= 6) custom |= !r.string().isEmpty();
                if (custom) warn(t("%1 · review subscription filters and network options", "%1 · 手机订阅筛选或网络选项需在电脑上重新设置").arg(g.value->name));
            }
            r.number();
            if (version == 1) {
                if (r.flag()) warn(t("%1 · selector imported as a group", "%1 · 选择器已转为普通分组").arg(g.value->name));
                g.front = r.id();
                g.landing = r.id();
            }
            r.end();
            index.insert(g.id, groups.size());
            groups << std::move(g);
        }
        QSet<qint64> profileIds;
        for (const auto &item : profiles) {
            const auto bytes = decode(item);
            Reader r(Reader(bytes).parcelArray());
            const int v = r.number();
            check(v == 0 || v == 1);
            const auto id = r.id(), group = r.id();
            check(id > 0 && !profileIds.contains(id) && index.contains(group));
            profileIds.insert(id);
            const int type = r.number();
            const auto order = r.id();
            r.id(); r.id(); r.number(); r.number(); r.string(); r.string();
            if (v == 1) { r.string(); r.id(); r.id(); }
            const auto bean = r.take(r.size());
            r.flag();
            r.end();
            try {
                supported(type == 0 || type == 1 || type == 2 || type == 4 || type == 6 ||
                          type == 15 || type == 20 || type == 22);
                bool review = false;
                auto profile = parseNode(type, Reader(bean), review);
                if (review) warn(t("Node #%1 · check transport and TLS options before connecting",
                                   "节点 #%1 · 连接前请复核传输及 TLS 验证设置").arg(id));
                groups[index[group]].nodes << Node{id, order, std::move(profile)};
            } catch (const Unsupported &) {
                partial = true;
                static const QHash<int, QString> types{
                    {0,"SOCKS"}, {1,"HTTP"}, {2,"Shadowsocks"}, {3,"SSR"}, {4,"VMess / VLESS"}, {6,"Trojan"},
                    {7,"Trojan-Go"}, {8,"Chain"}, {9,"Naive"}, {15,"Hysteria"}, {17,"SSH"}, {18,"WireGuard"},
                    {19,"ShadowTLS"}, {20,"TUIC"}, {21,"Mieru"}, {22,"AnyTLS"}, {23,"Juicity"},
                    {24,"Snell"}, {25,"Balancer"}, {998,"Custom JSON"}, {999,"Neko"}
                };
                const auto kind = types.value(type, t("type %1", "类型 %1").arg(type));
                warn(t("Skipped node #%1 (%2, unsupported protocol or options)",
                       "已跳过节点 #%1（%2，协议或选项不兼容）").arg(id).arg(kind));
            }
        }
        sortByOrder(groups);
        for (auto &g : groups) {
            sortByOrder(g.nodes);
            for (const auto &n : g.nodes) offsets.insert(n.id, offsets.size());
            if (names.size() < 40) {
                QString name = g.value->name.left(80).simplified();
                if (!g.value->url.isEmpty() && !name.contains(t("subscription", "订阅"), Qt::CaseInsensitive))
                    name += t(" (subscription)", "（订阅）");
                names << t("%1   ·   %2 nodes", "%1   ·   %2 个节点").arg(name).arg(g.nodes.size());
            }
        }
        for (auto &g : groups) {
            for (auto *hop : {&g.front, &g.landing}) {
                if (*hop <= 0) continue;
                if (!offsets.contains(*hop) || std::any_of(g.nodes.cbegin(), g.nodes.cend(),
                        [hop](const Node &n){ return n.id == *hop; })) {
                    *hop = 0;
                    partial = true;
                    warn(t("%1 · skipped missing or recursive hop", "%1 · 已跳过缺失或循环的前置／落地节点").arg(g.value->name));
                }
            }
        }
    }

    void readRules(const QJsonArray &source) {
        struct Entry { qint64 order; QJsonObject value; };
        QList<Entry> entries;
        for (const auto &v : source) {
            check(v.isObject());
            entries.append({v.toObject()["userOrder"].toInteger(), v.toObject()});
        }
        sortByOrder(entries);
        for (const auto &e : entries) {
            const auto &o = e.value;
            auto reason = t("unsupported conditions or action", "条件或分流动作不兼容");
            try {
                if (o.contains("packages") && (!o["packages"].isArray() || !o["packages"].toArray().isEmpty())) {
                    reason = t("Android app filter", "依赖安卓应用名单");
                    throw Unsupported{};
                }
                auto r = parseRule(o);
                const auto target = o["outbound"].toInteger();
                if (target > 0 && r->outboundID != blockID) {
                    reason = t("missing target node", "目标节点未随备份导入");
                    supported(offsets.contains(target));
                    targets.insert(route->Rules.size(), offsets.value(target));
                }
                route->Rules << r;
            } catch (const Unsupported &) {
                partial = true;
                warn(t("Skipped rule “%1” · %2", "已跳过规则「%1」· %2").arg(o["name"].toString().left(80), reason));
            }
        }
    }

    void readSettings(const QJsonArray &source) {
        bool hasDns = false;
        QSet<QString> seen;
        for (const auto &v : source) {
            const auto bytes = decode(v);
            Reader r(bytes);
            const auto key = r.parcelKey();
            check(!seen.contains(key));
            seen.insert(key);
            const int type = r.number();
            const auto raw = r.parcelArray();
            auto boolean = [&] { check(type == 1 && raw.size() == 1); return Reader(raw).flag(); };
            if (key == "remoteDns" || key == "directDns") {
                check(type == 5 && raw.isValidUtf8());
                auto value = QString::fromUtf8(raw).trimmed();
                if (value == "local") value = "localhost";
                auto &dest = key == "remoteDns" ? dns.remote_dns : dns.direct_dns;
                const auto old = dest;
                dest = value;
                if (value.isEmpty() || value.contains(QRegularExpression("[\\x00-\\x1f]")) || !dns.Problem().isEmpty()) {
                    dest = old;
                    partial = true;
                    warn(t("Incompatible DNS skipped · %1", "已跳过不兼容的 DNS · %1").arg(key));
                    continue;
                }
            } else if (key == "enableDnsRouting") dns.enable_dns_routing = boolean();
            else if (key == "enableFakeDns") dns.fake_dns = boolean();
            else if (key == "ipv6Mode") {
                qint64 mode = -1;
                if (type == 3 && raw.size() == 4) mode = qFromBigEndian<qint32>(raw.data());
                if (type == 4 && raw.size() == 8) mode = qFromBigEndian<qint64>(raw.data());
                if (type == 5) {
                    bool ok = false;
                    mode = QString::fromUtf8(raw).toInt(&ok);
                    if (!ok) mode = -1;
                }
                if (mode < 0 || mode > 3) { ++ignored; continue; }
                dns.remote_dns_disable_ipv6 = dns.direct_dns_disable_ipv6 = dns.fakeip_disable_ipv6 = mode == 0;
                if (mode > 1) warn(t("IPv6 enabled. Review address preference on Windows.", "已启用 IPv6，地址优先级需在电脑端复核。"));
            } else if (key == "bypassLanInCore") {
                if (boolean()) {
                    auto rule = std::make_shared<RouteRule>();
                    rule->name = t("Bypass LAN", "局域网直连");
                    rule->ip_is_private = true;
                    rule->outboundID = directID;
                    route->Rules << rule;
                }
                continue;
            } else { ++ignored; continue; }
            hasDns = true;
        }
        if (hasDns && dns.Problem().isEmpty()) {
            route->dns = dns;
            route->customDns = true;
        } else if (hasDns) {
            partial = true;
            warn(t("Incompatible DNS combination skipped", "已跳过不兼容的 DNS 设置组合"));
        }
        if (ignored) warn(t("%1 mobile or global settings left unchanged", "已略过 %1 项手机专用或全局设置").arg(ignored));
    }
};

MobileBackup::MobileBackup(bool chinese) : plan(std::make_unique<Plan>(chinese)) {}
MobileBackup::~MobileBackup() = default;
QString MobileBackup::error() const { return plan->error; }
bool MobileBackup::hasWarnings() const { return plan->warningCount > 0; }

bool MobileBackup::read(const QByteArray &bytes) {
    auto &p = *plan;
    if (std::exchange(p.started, true)) return false;
    try {
        const auto doc = QJsonDocument::fromJson(unpack(bytes));
        check(doc.isObject());
        const auto o = doc.object();
        if (o["version"].toInt() != 1) {
            p.error = p.t("Expected an OwnBox mobile backup, version 1.", "请选择 OwnBox 手机端导出的版本 1 备份。");
            return false;
        }
        auto array = [&](const char *key, int limit) {
            check(!o.contains(key) || (o[key].isArray() && o[key].toArray().size() <= limit));
            return o[key].toArray();
        };
        // Older mobile backups called this array "proxies". Never merge two node lists.
        check(!o.contains("profiles") || !o.contains("proxies"));
        const char *profileKey = o.contains("profiles") ? "profiles" : "proxies";
        check(o.contains("groups") == o.contains(profileKey));
        p.readGroups(array("groups", 1000), array(profileKey, 50000));
        p.readRules(array("rules", 10000));
        p.readSettings(array("settings", 4096));
        if (p.route->Rules.isEmpty() && !p.route->customDns) p.route.reset();
        if (!p.route && (p.groups.isEmpty() || (p.partial && p.offsets.isEmpty() && !p.subscriptions))) {
            p.error = p.t("No compatible content found.", "未找到可导入的兼容内容。");
            if (!p.warnings.isEmpty()) p.error += "\n" + p.warnings.front();
            return false;
        }
        if (p.route) {
            QSet<QString> used;
            auto q = dataManager->getDatabase().queryThrow("SELECT name FROM route_profiles");
            while (q->executeStep()) used.insert(QString::fromStdString(q->getColumn(0).getString()));
            p.route->name = uniqueName(used, p.t("OwnBox mobile", "OwnBox 手机端"));
        }
        p.ready = true;
        return true;
    } catch (...) {
        p.error = p.t("Invalid, oversized or unsupported mobile backup. Nothing imported.",
                      "备份损坏、超出限制或格式不兼容。未写入任何数据。");
        return false;
    }
}

QString MobileBackup::summary() const {
    const auto &p = *plan;
    return p.t("%1 groups    %2 nodes    %3 subscriptions    %4 rules", "%1 个分组    %2 个节点    %3 个订阅    %4 条规则")
        .arg(p.groups.size()).arg(p.offsets.size()).arg(p.subscriptions).arg(p.route ? p.route->Rules.size() : 0);
}

QString MobileBackup::details() const {
    const auto &p = *plan;
    QStringList lines;
    if (hasWarnings()) {
        lines << p.t("Compatibility notes · %1", "兼容性提示 · %1").arg(p.warningCount);
        lines << p.warnings;
        if (p.warningCount > p.warnings.size()) lines << "…";
        lines << "";
    }
    lines << p.names;
    if (p.groups.size() > p.names.size()) lines << "…";
    if (p.subscriptions) lines << p.t("Updates are manual until enabled.", "新订阅默认手动更新，可在分组设置中开启自动更新。");
    if (p.route) {
        if (!lines.isEmpty()) lines << "";
        lines << p.t("New routing profile · %1", "新增路由方案 · %1").arg(p.route->name);
        if (p.route->customDns) {
            // Only display the host. Paths and query strings may include credentials.
            auto host = [](const QString &s) {
                const auto u = QUrl::fromUserInput(s);
                return u.host().isEmpty() ? QStringLiteral("…") : u.host();
            };
            lines << p.t("Remote DNS · %1    Direct DNS · %2", "远程 DNS · %1    直连 DNS · %2").arg(host(p.dns.remote_dns), host(p.dns.direct_dns));
            auto state = [&](bool enabled){ return enabled ? p.t("On", "开启") : p.t("Off", "关闭"); };
            lines << p.t("DNS routing %1    FakeIP %2", "DNS 分流 %1    FakeIP %2").arg(state(p.dns.enable_dns_routing), state(p.dns.fake_dns));
        }
        lines << ((!p.partial && !p.groups.isEmpty())
                ? p.t("Applies to new groups only.", "仅对本次新增的分组启用。")
                : p.t("Review and enable in Routing.", "请在「路由策略」检查后手动启用。"));
        for (int i = 0; i < std::min<int>(10, p.route->Rules.size()); ++i) {
            auto &r = p.route->Rules[i];
            auto target = p.targets.contains(i) ? p.t("Node", "指定节点") :
                          r->outboundID == directID ? p.t("Direct", "直连") :
                          r->outboundID == blockID ? p.t("Block", "拦截") : p.t("Proxy", "代理");
            auto name = r->name.left(64).simplified();
            if (name.isEmpty()) name = p.t("Rule %1", "规则 %1").arg(i + 1);
            lines << QString("  %1  →  %2%3").arg(name, target, r->disabled ? p.t(" (off)", "（停用）") : QString());
        }
        if (p.route->Rules.size() > 10) lines << "…";
    }
    return lines.join('\n');
}

bool MobileBackup::commit() {
    auto &p = *plan;
    if (!std::exchange(p.ready, false)) return false;
    auto &gr = *dataManager->groupsRepo;
    auto &pr = *dataManager->profilesRepo;
    auto &rr = *dataManager->routesRepo;
    std::scoped_lock lock(gr.mutex, pr.mutex, rr.mutex);
    auto &db = gr.db;
    const int groups = int(p.groups.size()), nodes = int(p.offsets.size());
    // Reserve fresh IDs, persist all entities and append display order in one transaction.
    // Never publish a partially written group to any repo's identity map.
    const bool ok = db.transaction("MobileBackup", [&] {
        auto q = db.queryThrow(R"(
            UPDATE entity_ids SET group_last_id=group_last_id+?,
                profile_last_id=profile_last_id+?, route_profile_last_id=route_profile_last_id+?
            WHERE group_last_id >= COALESCE((SELECT MAX(id) FROM groups),0)
              AND profile_last_id >= COALESCE((SELECT MAX(id) FROM profiles),0)
              AND route_profile_last_id >= COALESCE((SELECT MAX(id) FROM route_profiles),0)
            RETURNING group_last_id,profile_last_id,route_profile_last_id
        )", groups, nodes, p.route ? 1 : 0);
        if (!q->executeStep()) return false;
        for (int i = 0; i < 3; ++i) {
            const auto id = q->getColumn(i).getInt64();
            if (id < 0 || id >= std::numeric_limits<int>::max()) return false;
        }
        int gid = q->getColumn(0).getInt() - groups;
        const int first = q->getColumn(1).getInt() - nodes + 1;
        const int rid = q->getColumn(2).getInt();
        if (q->executeStep()) return false;
        q.reset();
        for (auto &section : p.groups) {
            auto &g = *section.value;
            g.id = ++gid;
            if (section.front > 0) g.front_proxy_id = first + p.offsets.value(section.front);
            if (section.landing > 0) g.landing_proxy_id = first + p.offsets.value(section.landing);
            if (p.route && !p.partial) g.route_id = rid;
            for (auto &n : section.nodes) {
                auto &node = *n.value;
                node.id = node.outbound->profile_id = first + p.offsets.value(n.id);
                node.gid = gid;
                g.profiles << node.id;
            }
            gr.writeRow(g, gid);
            db.execThrow("INSERT INTO groups_order(group_id,display_order) SELECT ?,COALESCE(MAX(display_order),-1)+1 FROM groups_order", gid);
            QList<std::shared_ptr<Profile>> members;
            members.reserve(section.nodes.size());
            for (const auto &n : section.nodes) members.append(n.value);
            pr.insertImported(members);
        }
        if (p.route) {
            p.route->id = rid;
            for (auto it = p.targets.cbegin(); it != p.targets.cend(); ++it)
                p.route->Rules[it.key()]->outboundID = first + it.value();
            rr.writeRows(p.route.get(), rid);
        }
        return true;
    });
    if (!ok) p.error = p.t("Import failed. All changes rolled back.", "导入失败，已回滚本次更改。");
    else {
        if (groups) {
            // New groups become visible only once every row has committed.
            for (const auto &section : p.groups) gr.memMap[section.value->id] = section.value;
            ++gr.revision;
        }
        if (nodes) ++pr.revision;
        if (p.route) ++rr.revision;
    }
    return ok;
}
} // namespace Configs
