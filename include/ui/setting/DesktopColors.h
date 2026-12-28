#pragma once
#include <QString>

// The shell, tool windows and popups share one palette in both modes.
struct DesktopColors {
    bool dark;
    QString ink() const { return dark ? "#ecf2fd" : "#182641"; }
    QString secondary() const { return dark ? "#a4b4ce" : "#62718c"; }
    QString accent() const { return dark ? "#91b8ff" : "#245fd6"; }

    QString apply(QString style) const {
        style.replace("@panel", dark ? "#192335" : "#ffffff")
             .replace("@bg", dark ? "#101724" : "#f4f7fc")
             .replace("@edge", dark ? "#2e3e55" : "#e1e8f3")
             .replace("@field", dark ? "#111d2e" : "#ffffff")
             .replace("@line", dark ? "#40526b" : "#cdd9ea")
             .replace("@soft", secondary()).replace("@fg", ink())
             .replace("@accent", accent())
             .replace("@active", dark ? "#233e67" : "#eaf2ff")
             .replace("@hover", dark ? "#283a55" : "#f1f5fb")
             .replace("@band", dark ? "#202f46" : "#f5f8fc")
             .replace("@red", dark ? "#ffa5ad" : "#b22a43")
             .replace("@danger", dark ? "#4c2433" : "#fff0f3")
             .replace("@off", dark ? "#8999b1" : "#78879c");
        return style;
    }
};
