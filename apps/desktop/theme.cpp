#include "controls.hpp"
#include <QResizeEvent>
#include <QWheelEvent>
#include "view.hpp"
void Window::theme() {
    for (auto b : findChildren<QPushButton *>()) {
        auto name = b->property("glyph").toString();
        if (!name.isEmpty()) b->setIcon(glyph(name));
    }
    setStyleSheet(themed(Text(R"(
 QWidget { font-size:%1px;color:#203943;background:#f1f5f8; }
 QFrame#header, QFrame#compose {background:#ffffff; border:0 solid #dbe3ea;}
 QFrame#header {border-bottom-width:1px;}
 QFrame#compose {border-top-width:1px;}
 QLabel#status {font-weight:600;color:#203943;background:transparent;}
 QPushButton { background:#ffffff;border:1px solid #ced9e1;padding:9px 15px;border-radius:10px; }
 QPushButton:hover { background:#dcf1ee; }
 QPushButton#primary { background:#087e70;color:white;border:none;font-weight:bold; }
 QPushButton#primary:hover { background:#147b71; }
 QPushButton#pair {background:#e4f5ef;color:#086958;border:none;padding:9px 16px;border-radius:12px;}
 QPushButton#pair:hover {background:#cef0e6;}
 QPushButton#icon, QPushButton#send {border:none;border-radius:14px;padding:0;background:transparent;}
 QPushButton#icon:hover {background:#eaf0f4;}
 QPushButton#icon::menu-indicator {image:none;width:0;}
 QPushButton#send {background:#087e70;}
 QPushButton#send:hover {background:#09695f;}
 QLineEdit {background:#f6f8fa;border:1px solid #ced9e1;padding:10px 14px;border-radius:14px;}
 QLineEdit:focus { border:1px solid #269886; }
 QListWidget { border:none; outline:none; padding:5px 10px; }
 QListWidget::item, QListWidget::item:selected, QListWidget::item:hover { background:transparent; }
 QMenu {background:#ffffff;border:1px solid #ced9e1;padding:6px;}
 QMenu::item {background:transparent;padding:9px 22px 9px 32px;border-radius:7px;}
 QMenu::item:selected { background:#dcf1ee; }
 QMenu::separator {height:1px;margin:4px 6px;background:#ced9e1;}
 )").arg(px(15))));
}


void Window::setZoom(int percent) {
    zoom = qBound(80, percent, 150);
    settings.setValue("zoom", zoom);
    theme();
    if (!state.isEmpty()) render(state);
}

void Window::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width()) resizeDelay.start(90);
}

bool Window::eventFilter(QObject *obj, QEvent *event) {
    if (obj == list->viewport() && event->type() == QEvent::Resize && multi)
        QTimer::singleShot(0, this, [this] { updateRange(); });
    if (obj == list->viewport() && event->type() == QEvent::Wheel) {
        auto wheel = static_cast<QWheelEvent *>(event);
        if ((wheel->modifiers() & Qt::ControlModifier) && wheel->angleDelta().y()) {
            setZoom(zoom + (wheel->angleDelta().y() > 0 ? 10 : -10));
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}
