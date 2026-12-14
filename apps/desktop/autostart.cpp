#include "view.hpp"
#include <QPainter>
#include <QCheckBox>

namespace {
#ifdef Q_OS_WIN
const QString runKey = R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run)";
QString command() {
    return QString("\"%1\" --tray --autostart").arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
}
bool enabledAtLogin() {
    QSettings run(runKey,QSettings::NativeFormat);
    return run.value("LANTransfer").toString()==command();
}
bool setAtLogin(bool enable) {
    QSettings run(runKey,QSettings::NativeFormat);
    if (enable) run.setValue("LANTransfer",command());
    else run.remove("LANTransfer");
    run.sync();
    return run.status()==QSettings::NoError && enabledAtLogin()==enable;
}
#else
QString entry() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + "/autostart/near-chat.desktop";
}
bool enabledAtLogin() {
    QFile file(entry());
    if (!file.open(QIODevice::ReadOnly)) return false;
    auto data=file.readAll().replace("\r\n","\n").split('\n');
    return data.contains("Type=Application") && !data.contains("Hidden=true") &&
        !data.contains("X-GNOME-Autostart-enabled=false") &&
        std::any_of(data.begin(),data.end(),[](const QByteArray &line){
            return line.startsWith("Exec=") && line.endsWith(" --tray --autostart");
        });
}
bool setAtLogin(bool enable) {
    auto path=entry();
    // Hidden overrides the package's XDG entry for this user.
    if (!enable && !QFile::exists("/etc/xdg/autostart/near-chat.desktop"))
        return !QFile::exists(path) || QFile::remove(path);
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    auto exe=QCoreApplication::applicationFilePath();
    if (exe.contains('\n') || exe.contains('\r')) return false;
    // Desktop entries unescape the string before parsing quoted Exec arguments.
    exe.replace("\\","\\\\").replace("\"","\\\"").replace("$","\\$").replace("`","\\`")
       .replace("%","%%").replace("\\","\\\\");
    auto data=QString("[Desktop Entry]\nType=Application\nName=互传\nIcon=near-chat\n"
                      "Terminal=false\nExec=\"%1\" --tray --autostart\n").arg(exe).toUtf8();
    if (!enable) data+="Hidden=true\n";
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data)==data.size() && file.commit();
}
#endif

class LoginSwitch final : public QCheckBox {
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        QRectF track=QRectF(rect()).adjusted(2,2,-2,-2);
        auto radius=track.height()/2;
        p.setBrush(QColor(isChecked() ? "#087e70" : darkMode() ? "#51626f" : "#a0afbb"));
        p.drawRoundedRect(track,radius,radius);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(isChecked()?track.right()-radius:track.left()+radius,track.center().y()),
                      radius-3,radius-3);
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QColor("#23b698"));
            p.drawRoundedRect(track.adjusted(-1,-1,1,1),radius+1,radius+1);
        }
    }
};
}

void initializeLoginDefault() {
#ifdef Q_OS_WIN
    QSettings run(runKey,QSettings::NativeFormat);
    if (run.contains("LANTransfer")) return;
#else
    if (QFile::exists(entry())) return;
#endif
    if (!setAtLogin(true)) qWarning("Could not enable login startup");
}

void Window::addAutostart(QHBoxLayout *row) {
    auto toggle=new LoginSwitch;
    toggle->setFixedSize(qBound(48,px(48),60),qBound(28,px(28),34));
    toggle->setAccessibleName("开机自启");
    toggle->setToolTip("登录系统后在后台启动互传");
    toggle->setCursor(Qt::PointingHandCursor);
    toggle->setChecked(enabledAtLogin());
    row->addWidget(toggle);
    connect(toggle,&QCheckBox::clicked,toggle,[toggle](bool checked){
        if (setAtLogin(checked)) return;
        toggle->setChecked(enabledAtLogin());
        QMessageBox::warning(toggle->window(),"开机自启","无法更新系统启动项，请检查当前用户的写入权限。");
    });
}
