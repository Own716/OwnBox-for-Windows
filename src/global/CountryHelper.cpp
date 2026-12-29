#include "include/global/CountryHelper.hpp"

#include <QHash>
#include <atomic>

namespace {
#ifdef Q_OS_MACOS
    std::atomic_bool flagFontAvailable{true};
#else
    std::atomic_bool flagFontAvailable{false};
#endif
}

void SetCountryFlagFontAvailable(bool available) {
    flagFontAvailable.store(available, std::memory_order_relaxed);
}

QString CountryNameToCode(const QString& countryName) {
    return CountryMap.value(countryName, "");
}

QString CountryCodeToName(const QString& countryCode) {
    static const QHash<QString, QString> names = [] {
        QHash<QString, QString> reverse;
        for (auto it = CountryMap.cbegin(); it != CountryMap.cend(); ++it) reverse.insert(it.value(), it.key());
        return reverse;
    }();
    return names.value(countryCode.trimmed().toUpper());
}

QString CountryCodeToFlag(const QString& countryCode) {
    const auto code = countryCode.trimmed().toUpper();
    if (code.size() != 2) return {};
    for (const auto ch : code)
        if (ch < u'A' || ch > u'Z') return {};
    if (!flagFontAvailable.load(std::memory_order_relaxed) || CountryCodeToName(code).isEmpty()) return code;
    const char32_t flag[]{0x1F1E6u + code[0].unicode() - u'A', 0x1F1E6u + code[1].unicode() - u'A'};
    return QString::fromUcs4(flag, 2);
}
