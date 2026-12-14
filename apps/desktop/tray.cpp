#include "view.hpp"
#include "controls.hpp"
#include <QInputDialog>
#include <QActionGroup>
#include <QCloseEvent>
#include <QSystemTrayIcon>

void Window::restore() {
    setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
}

void Window::setupTray(QHBoxLayout *bar) {
    auto options = new QMenu(this);
    options->addAction("我的头像",this,&Window::chooseAvatar);
    options->addAction("更换配对码", this, [this] { editCode(); });
    auto manual = options->addAction("手动连接", this, [this] {
        QStringList hosts;
        for (auto a : QNetworkInterface::allAddresses())
            if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
                hosts << a.toString();
        auto ip = QInputDialog::getText(this, "手动连接", "本机 " + hosts.join("  ") + "\n对端 IP").trimmed();
        if (!ip.isEmpty()) pair(ip);
    });
    connect(options, &QMenu::aboutToShow, this, [this, manual] { manual->setEnabled(!state["active"].toBool()); });
    auto appearance = options->addMenu("外观");
    auto modes = new QActionGroup(appearance);
    for (Text mode : {"auto","light","dark"}) {
        auto item = appearance->addAction(mode=="auto" ? "跟随系统" : mode=="dark" ? "深色" : "浅色");
        modes->addAction(item);
        item->setCheckable(true);
        item->setChecked(settings.value("appearance","auto").toString()==mode);
        connect(item, &QAction::triggered, this, [this,mode] {
            settings.setValue("appearance",mode);
            qApp->setProperty("appearance",mode);
            theme();
            if (!state.isEmpty()) render(state);
        });
    }
    auto scale = options->addMenu("界面缩放");
    scale->addAction("放大    Ctrl++", this, [this] { setZoom(zoom + 10); });
    scale->addAction("缩小    Ctrl+-", this, [this] { setZoom(zoom - 10); });
    scale->addAction("还原    Ctrl+0", this, [this] { setZoom(100); });
    auto group = new QActionGroup(options);
    const bool hide = settings.value("closeToTray", true).toBool();
    options->addSection("关闭窗口时");
    for (bool toTray : {true, false}) {
        auto action = options->addAction(toTray ? "最小化到系统托盘" : "直接退出");
        group->addAction(action);
        action->setCheckable(true);
        action->setChecked(hide == toTray);
        connect(action, &QAction::triggered, this, [this, toTray] {
            settings.setValue("closeToTray", toTray);
            settings.sync();
        });
    }
    auto preferences = new QPushButton;
    iconButton(preferences, "settings", "设置");
    preferences->setMenu(options);
    bar->addWidget(preferences);
    auto menu = new QMenu(this);
    menu->addAction("打开互传", this, &Window::restore);
    menu->addSeparator();
    menu->addAction("退出互传", qApp, &QApplication::quit);
    auto tray = new QSystemTrayIcon(windowIcon(), this);
    tray->setToolTip("互传");
    tray->setContextMenu(menu);
    connect(tray, &QSystemTrayIcon::activated, this, [this](auto reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            restore();
    });
    tray->show();
}

void Window::closeEvent(QCloseEvent *event) {
    if (!qApp->isSavingSession() && settings.value("closeToTray", true).toBool() &&
        QSystemTrayIcon::isSystemTrayAvailable()) {
        event->ignore();
        hide();
        return;
    }
    QWidget::closeEvent(event);
}
