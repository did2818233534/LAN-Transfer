#include <QResizeEvent>
#include <QWheelEvent>
#include "view.hpp"
void Window::theme() {
    setStyleSheet(Text(R"(
 QWidget { font-size:%1px;color:#193735;background:#f3f6f9; }
 QLabel#status { font-weight:600;color:#306960; }
 QPushButton { background:#ffffff;border:1px solid #aab8c1;padding:9px 15px;border-radius:10px; }
 QPushButton:hover { background:#dcf1ee; }
 QPushButton#primary { background:#11665f;color:white;border:none;font-weight:bold; }
 QPushButton#primary:hover { background:#147b71; }
 QLineEdit { background:#ffffff;border:1px solid #aab8c1;padding:11px;border-radius:10px; }
 QLineEdit:focus { border:1px solid #269886; }
 QListWidget { border:none; outline:none; }
 QListWidget::item, QListWidget::item:selected, QListWidget::item:hover { background:transparent; }
 QMenu {background:#ffffff;border:1px solid #aab8c1;padding:5px;}
 QMenu::item {background:transparent;padding:8px 24px;border-radius:5px;}
 QMenu::item:selected { background:#dcf1ee; }
 QMenu::separator {height:1px;margin:4px 6px;background:#aab8c1;}
 )").arg(px(15)));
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
    if (obj == list->viewport() && event->type() == QEvent::Wheel) {
        auto wheel = static_cast<QWheelEvent *>(event);
        if ((wheel->modifiers() & Qt::ControlModifier) && wheel->angleDelta().y()) {
            setZoom(zoom + (wheel->angleDelta().y() > 0 ? 10 : -10));
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}
