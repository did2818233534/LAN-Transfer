#pragma once
#include <QSettings>
#include <QApplication>
#include <QPalette>

inline bool darkMode() {
    const auto mode = qApp->property("appearance").toString();
    if (mode == "dark" || mode == "light") return mode == "dark";
#ifdef Q_OS_WIN
    QSettings prefs("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                    QSettings::NativeFormat);
    return !prefs.value("AppsUseLightTheme", 1).toBool();
#else
    return qApp->palette().window().color().lightness() < 128;
#endif
}

inline QString themed(QString css) {
    if (!darkMode()) return css;
    static const QHash<QString,QString> colors{
        {"#f1f5f8","#14181d"},{"#ffffff","#232a31"},{"#f6f8fa","#191f25"},
        {"#203943","#e6edf3"},{"#284450","#dae5ed"},{"#607482","#afbeca"},
        {"#dbe3ea","#323d47"},{"#ced9e1","#41505c"},{"#cbd7df","#41505c"},
        {"#086958","#78e4c7"},{"#e4f5ef","#173e37"},{"#d7f5eb","#174c41"},
        {"#a7decb","#317968"},{"#dcf1ee","#254d47"},{"#cef0e6","#24544b"},
        {"#eaf0f4","#35414c"},{"#eaf3f5","#35414c"},{"#cc4149","#ff929b"},
        {"#ad382e","#ff929b"},{"#9baebc","#586b7b"}
    };
    for (auto i=colors.cbegin(); i!=colors.cend(); ++i) css.replace(i.key(),i.value());
    return css;
}
