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
 QFrame#titleBar {background:#ffffff;}
 QFrame#titleBar QLabel {background:transparent;font-size:14px;font-weight:600;}
 QFrame#header, QFrame#compose {background:#ffffff; border:0 solid #dbe3ea;}
 QFrame#header {border-bottom-width:1px;}
 QFrame#compose {border-top-width:1px;}
 QPlainTextEdit#message {background:#ffffff;border:0;padding:2px 0;selection-background-color:#087e70;selection-color:white;}
 QPushButton#post {background:#087e70;border:none;color:white;padding:7px 24px;border-radius:10px;font-weight:600;}
 QPushButton#post:hover {background:#09695f;}
 QPushButton#post:disabled {background:#e4f5ef;color:#607482;}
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
 QDialog#panel {background:#ffffff;border:1px solid #9baebc;border-radius:18px;}
 QDialog#panel QWidget {background:transparent;font-size:%2px;}
 QDialog#panel QLabel#heading {font-size:19px;font-weight:600;}
 QDialog#panel QFrame#rule {background:#dbe3ea;}
 QDialog#panel QFrame#rail {background:#f1f5f8;border-radius:11px;}
 QDialog#panel QPushButton {border:1px solid #ced9e1;border-radius:9px;padding:8px 12px;}
 QDialog#panel QPushButton#quiet, QDialog#panel QPushButton#choice,
 QDialog#panel QPushButton#dismiss {border:none;padding:7px 10px;}
 QDialog#panel QPushButton#dismiss {font-size:21px;padding:0;color:#607482;}
 QDialog#panel QPushButton:hover {background:#eaf0f4;}
 QDialog#panel QPushButton#choice:checked {background:#e4f5ef;color:#086958;font-weight:600;}
 QDialog#panel QPushButton#primary {background:#087e70;color:white;border:none;padding:9px 24px;}
 QDialog#panel QPushButton#primary:hover {background:#09695f;}
 QDialog#panel QPushButton#tile {padding:4px;border:2px solid transparent;border-radius:13px;}
 QDialog#panel QPushButton#tile:checked {border-color:#23b698;background:#e4f5ef;}
 QDialog#panel QPushButton:disabled {color:#728391;}
 QDialog#panel QLineEdit {background:#f6f8fa;}
 QLineEdit {background:#f6f8fa;border:1px solid #ced9e1;padding:10px 14px;border-radius:14px;}
 QLineEdit:focus { border:1px solid #269886; }
 QScrollBar:vertical {background:transparent;width:9px;margin:1px;}
 QScrollBar::handle:vertical {background:#9baebc;min-height:26px;border-radius:4px;}
 QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
 QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
 QListWidget { border:none; outline:none; padding:5px 10px; }
 QListWidget::item, QListWidget::item:selected, QListWidget::item:hover { background:transparent; }
 QMenu {background:#ffffff;border:1px solid #ced9e1;padding:6px;}
 QMenu::item {background:transparent;padding:9px 22px 9px 32px;border-radius:7px;}
 QMenu::item:disabled {color:#8898a3;}
 QMenu::item:selected { background:#dcf1ee; }
 QMenu::separator {height:1px;margin:4px 6px;background:#ced9e1;}
 )").arg(px(15)).arg(qBound(14,px(14),18))));
}


void Window::setZoom(int percent) {
    zoom = qBound(80, percent, 150);
    settings.setValue("zoom", zoom);
    theme();
    updateComposer();
    if (!state.isEmpty()) render(state);
}

void Window::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updateComposer();
    if (event->size().width() != event->oldSize().width()) resizeDelay.start(90);
}

bool Window::eventFilter(QObject *obj, QEvent *event) {
    if (obj==this && event->type()==QEvent::HoverMove && testAttribute(Qt::WA_SetCursor) &&
        contentsRect().marginsRemoved(layout()->contentsMargins()).contains(static_cast<QHoverEvent *>(event)->position().toPoint()))
        unsetCursor();
    if (obj == input && event->type() == QEvent::KeyPress) {
        auto key=static_cast<QKeyEvent *>(event);
        if (key->matches(QKeySequence::Paste) && pasteFiles()) return true;
        if (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
            if (key->modifiers() & Qt::ShiftModifier) input->insertPlainText("\n");
            else if (!key->isAutoRepeat()) sendDrafts();
            return true;
        }
    }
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
