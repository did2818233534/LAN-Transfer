#include "view.hpp"
#include "controls.hpp"
#include <QCloseEvent>
#include <QSystemTrayIcon>

void Window::restore() {
    // A second launch or tray activation must not raise chat over its dialog.
    if (auto dialog = QApplication::activeModalWidget()) {
        if (dialog->isMinimized()) dialog->showNormal();
        dialog->raise();
        dialog->activateWindow();
        return;
    }
    showMaximized();
    raise();
    activateWindow();
    if (promptOnRestore) {
        promptOnRestore=false;
        pair();
    }
}

void Window::setupTray(QHBoxLayout *bar) {
    auto preferences = new QPushButton;
    iconButton(preferences, "settings", "设置");
    connect(preferences,&QPushButton::clicked,this,&Window::preferences);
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
