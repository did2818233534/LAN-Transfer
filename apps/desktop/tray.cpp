#include "view.hpp"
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
    auto preferences = new QPushButton("设置");
    preferences->setMenu(options);
    bar->addWidget(preferences);
    auto menu = new QMenu(this);
    menu->addAction("打开近传", this, &Window::restore);
    menu->addSeparator();
    menu->addAction("退出近传", qApp, &QApplication::quit);
    auto tray = new QSystemTrayIcon(windowIcon(), this);
    tray->setToolTip("近传");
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
