#include "view.hpp"
#include "fileicon.hpp"
#include "controls.hpp"
#include <QShortcut>
#include <QToolTip>

namespace {
QStringList clipboardFiles() {
    const auto data=QApplication::clipboard()->mimeData();
    if (!data) return {};
    auto urls=data->urls();
    // Some Linux file managers put the operation on the first line.
    if (urls.isEmpty() && data->hasFormat("x-special/gnome-copied-files")) {
        auto lines=data->data("x-special/gnome-copied-files").split('\n');
        for (const auto &line:lines.mid(1)) urls.append(QUrl::fromEncoded(line.trimmed()));
    }
    QStringList files;
    for (const auto &url:urls)
        if (url.isLocalFile() && !url.toLocalFile().isEmpty()) files<<url.toLocalFile();
    return files;
}
}

void Window::setupDrafts(QVBoxLayout *layout) {
    drafts->setSelectionMode(QAbstractItemView::NoSelection);
    drafts->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    drafts->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    drafts->setAccessibleName("待发送文件");
    drafts->hide();
    layout->addWidget(drafts);
    input->installEventFilter(this);
    connect(new QShortcut(QKeySequence::Paste,this),&QShortcut::activated,this,[this] {
        if (pasteFiles()) input->setFocus();
    });
    input->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(input,&QWidget::customContextMenuRequested,this,[this](QPoint point) {
        auto files=clipboardFiles();
        auto at=input->mapToGlobal(point);
        QMenu menu(input);
        menu.setAttribute(Qt::WA_TranslucentBackground);
        menu.setStyleSheet(themed(R"(
            QMenu {background:#ffffff;border:1px solid #9baebc;border-radius:13px;padding:6px;}
            QMenu::item {padding:9px 14px 9px 10px;border-radius:8px;}
            QMenu::item:selected {background:#dcf1ee;color:#086958;}
            QMenu::icon {padding-left:9px;padding-right:6px;}
            QMenu::separator {height:1px;background:#dbe3ea;margin:5px 10px;}
        )"));
        if (!files.isEmpty())
            menu.addAction(glyph("paste"),"粘贴文件\tCtrl+V",this,[this,files]{queueFiles(files);});
        else if (!QApplication::clipboard()->text().isEmpty())
            menu.addAction(glyph("paste"),"粘贴\tCtrl+V",input,&QLineEdit::paste);
        if (input->hasSelectedText()) {
            menu.addAction(glyph("copy"),"复制\tCtrl+C",input,&QLineEdit::copy);
            menu.addAction(glyph("cut"),"剪切\tCtrl+X",input,&QLineEdit::cut);
            menu.addAction(glyph("delete"),"删除\tDel",input,&QLineEdit::del);
        }
        if (!input->text().isEmpty())
            menu.addAction(glyph("all"),"全选\tCtrl+A",input,&QLineEdit::selectAll);
        if (input->isUndoAvailable() || input->isRedoAvailable()) {
            menu.addSeparator();
            if (input->isUndoAvailable()) menu.addAction(glyph("undo"),"撤销\tCtrl+Z",input,&QLineEdit::undo);
            if (input->isRedoAvailable()) menu.addAction(glyph("redo"),"重做\tCtrl+Y",input,&QLineEdit::redo);
        }
        if (menu.isEmpty()) return;
        QPainterPath outline;
        outline.addRoundedRect(QRectF(QPointF(),menu.sizeHint()),13,13);
        menu.setMask(QRegion(outline.toFillPolygon().toPolygon()));
        at.setY(at.y()-menu.sizeHint().height()-6);
        menu.setActiveAction(menu.actions().first());
        menu.exec(at);
    });
}

void Window::resizeDrafts() {
    drafts->setVisible(drafts->count()>0);
    drafts->setFixedHeight(12+qMin(3,drafts->count())*54);
    input->setPlaceholderText(drafts->count() ? Text("待发送 %1 个文件，可输入消息").arg(drafts->count()) : "输入消息");
}

void Window::queueFiles(const QStringList &paths) {
    QSet<Text> seen;
    for (int i=0;i<drafts->count();++i) seen.insert(drafts->item(i)->data(Qt::UserRole).toString());
    int skipped=0;
    for (const auto &path:paths) {
        QFileInfo f(path);
        if (!f.isFile() || !f.isReadable()) { ++skipped; continue; }
        auto file=f.absoluteFilePath();
        if (seen.contains(file)) continue;
        seen.insert(file);
        auto item=new QListWidgetItem(drafts);
        item->setData(Qt::UserRole,file);
        item->setSizeHint({0,54});
        auto row=new QWidget;
        auto bar=new QHBoxLayout(row);
        bar->setContentsMargins(10,4,8,4);
        bar->setSpacing(10);
        auto icon=new FileIcon(f.fileName());
        icon->setFixedSize(30,38);
        bar->addWidget(icon);
        auto name=new QLabel;
        name->setTextFormat(Qt::PlainText);
        name->setToolTip(Qt::convertFromPlainText(file));
        name->setText(name->fontMetrics().elidedText(f.fileName(),Qt::ElideMiddle,260));
        name->setMinimumWidth(0);
        bar->addWidget(name,1);
        bar->addWidget(new QLabel(QLocale().formattedDataSize(f.size())));
        auto remove=button(bar,"×",[this,item]{
            delete drafts->takeItem(drafts->row(item));
            resizeDrafts();
            input->setFocus();
        });
        remove->setFixedSize(32,32);
        remove->setStyleSheet("QPushButton { padding:0; font-size:20px; }");
        remove->setAccessibleName("移除 "+f.fileName());
        remove->setToolTip("移除");
        drafts->setItemWidget(item,row);
    }
    resizeDrafts();
    drafts->scrollToBottom();
    if (skipped) QToolTip::showText(input->mapToGlobal(QPoint(0,0)),"已跳过文件夹或不可读取的文件",input);
}

void Window::sendDrafts() {
    auto text=input->text();
    if (text.toUtf8().size()>65536) {
        info->setText("消息超过 64 KiB");
        return;
    }
    QStringList paths;
    for (int i=0;i<drafts->count();++i) {
        QFileInfo f(drafts->item(i)->data(Qt::UserRole).toString());
        if (!f.isFile() || !f.isReadable()) {
            drafts->scrollToItem(drafts->item(i));
            QToolTip::showText(input->mapToGlobal(QPoint(0,0)),"文件不可读，请移除后重试："+f.fileName(),input);
            return;
        }
        paths<<f.absoluteFilePath();
    }
    if (!text.isEmpty()) submit({{"op","post"},{"text",text}});
    for (const auto &file:paths) sendFile(file);
    input->clear();
    drafts->clear();
    resizeDrafts();
    input->setFocus();
}

bool Window::pasteFiles() {
    auto files=clipboardFiles();
    if (files.isEmpty()) return false;
    queueFiles(files);
    return true;
}
