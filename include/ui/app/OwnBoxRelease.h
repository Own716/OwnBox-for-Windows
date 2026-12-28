#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVersionNumber>

namespace OwnBoxRelease {
    inline const QString repo = QStringLiteral("https://github.com/Own716/OwnBox-for-Windows/releases");
    inline constexpr qint64 maxAssetBytes = 192LL * 1024 * 1024;

    struct Release {
        QVersionNumber version;
        bool preview = false;
        QString notes, page, download;
        QByteArray sha256;
        qint64 bytes = 0;
    };

    // Use the numeric tag, independent of API sort order. Never follow a URL
    // supplied by release notes or substitute a similarly named asset.
    inline Release newest(const QJsonArray &feed, bool previews) {
        static const QRegularExpression tagPattern(QStringLiteral(R"(^v([0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6})$)"));
        static const QRegularExpression hashPattern(QStringLiteral("^sha256:[a-f0-9]{64}$"));
        Release result;
        for (const auto &entry : feed) {
            const auto data = entry.toObject();
            const bool preview = data["prerelease"].toBool();
            if (data["draft"].toBool(true) || !data["prerelease"].isBool() || (preview && !previews)) continue;
            const QString tag = data["tag_name"].toString();
            const auto match = tagPattern.match(tag);
            if (!match.hasMatch()) continue;
            const auto version = QVersionNumber::fromString(match.captured(1));
            if (version <= result.version) continue;
            result = {version, preview, data["body"].toString(), repo + "/tag/" + tag, {}, {}, 0};
            const QString name = "OwnBox-" + version.toString() + "-Windows-x64" + (preview ? "-preview.zip" : ".zip");
            const QString url = repo + "/download/" + tag + "/" + name;
            const auto assets = data["assets"].toArray();
            for (const auto &item : assets) {
                const auto asset = item.toObject();
                const auto hash = asset["digest"].toString();
                const auto size = asset["size"].toInteger();
                if (asset["name"].toString() != name || asset["browser_download_url"].toString() != url ||
                    !hashPattern.match(hash).hasMatch() || size < 1 || size > maxAssetBytes) continue;
                result.download = url;
                result.sha256 = hash.mid(7).toLatin1();
                result.bytes = size;
                break;
            }
        }
        return result;
    }
}
