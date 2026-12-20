#include "view.hpp"
#include <QPainterPath>
#include "controls.hpp"
#include <QStyle>
#include <QToolButton>
#include <QWidgetAction>
#include <QScreen>

static bool isPhoto(const Obj &m) {
    return m.contains("source") && (!m["thumb"].toString().isEmpty() ||
        QMimeDatabase().mimeTypeForFile(m["name"].toString(),QMimeDatabase::MatchExtension).name().startsWith("image/"));
}

void Window::selection(QVBoxLayout *layout) {
    auto actions = new QWidget;
    auto toolbar = new QHBoxLayout(actions);
    toolbar->setContentsMargins(0, 0, 0, 0);
    toolbar->setSpacing(4);
    auto receive = button(toolbar, "下载", [this] { act("get"); });
    button(toolbar, "转发", [this] { act("forward"); });
    auto save = button(toolbar, "另存为", [this] { act("save"); });
    auto cancel = button(toolbar, "取消传输", [this] { act("cancel"); });
    button(toolbar, "删除", [this] { act("delete"); });
    toolbar->addStretch();
    auto finish = [this, actions] {
        multi = false;
        updateRange();
        list->clearSelection();
        actions->hide();
    };
    button(toolbar, "完成", finish);
    actions->setStyleSheet(themed("QPushButton {padding:8px 9px;}"));
    layout->addWidget(actions);
    actions->hide();
    connect(list, &QListWidget::customContextMenuRequested, this, [=, this](QPoint p) {
        auto item = list->itemAt(p);
        if (!item) return;
        auto m = item->data(256).toJsonObject();
        QMenu menu(this);
        menu.setAttribute(Qt::WA_TranslucentBackground);
        menu.setStyleSheet(themed("QMenu { background:#ffffff; border:1px solid #cbd7df; border-radius:15px; padding:5px; }"
                           "QToolButton {background:#ffffff; border:none; border-radius:10px; color:#284450;}"
                           "QToolButton#delete {color:#cc4149;}"
                           "QToolButton:hover,QToolButton:focus {background:#eaf3f5;}"
                           "QToolButton#delete:hover {background:#fff0ef;}"));
        auto strip = new QWidget;
        strip->setStyleSheet(themed("QWidget#strip {background:transparent;}"));
        strip->setObjectName("strip");
        auto row = new QGridLayout(strip);
        QList<QToolButton *> tools;
        row->setContentsMargins(0,0,0,0);
        row->setSpacing(1);
        auto add = [&](Text name, Text op, std::function<void()> fn = {}) {
            auto tool = new QToolButton;
            tool->setObjectName(op);
            tool->setText(name);
            tool->setIcon(glyph(op));
            tool->setIconSize(QSize(px(22),px(22)));
            tool->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            tool->setFixedSize(px(76),px(66));
            tool->setCursor(Qt::PointingHandCursor);
            tool->setStyleSheet(themed(Text("font-size:%1px").arg(px(13))));
            connect(tool, &QToolButton::clicked, &menu, [this, &menu, fn, op, m] {
                menu.close();
                if (fn) fn(); else act(op,m);
            });
            tools.append(tool);
        };
        bool text = m["name"].toString().isEmpty();
        if (text) add("复制", "copy");
        if (!text && m.contains("source")) {
            if (isPhoto(m)) add("复制图片","photo",[this,m]{localAction("copyImage",m);});
            add("复制文件","copy",[this,m]{localAction("copyFile",m);});
            add("打开","open",[this,m]{localAction("open",m);});
            add("所在目录","folder",[this,m]{localAction("folder",m);});
        }
        if (m.contains("progress")) add("取消传输", "cancel");
        else if (!text && !m.contains("source")) add("下载", "get");
        if (text || m.contains("source")) {
            if (!m["pending"].toBool()) add("转发", "forward");
            add("另存为", "save");
        }
        if (multi) add("退出多选", "multi", finish);
        else add("多选", "multi", [this, actions, m] {
            // The timeline can refresh while the popup is open.
            for (int i = 0; i < list->count(); ++i) {
                auto row = list->item(i);
                if (row->data(256).toJsonObject()["id"] != m["id"]) continue;
                multi = true;
                row->setSelected(true);
                actions->show();
                QTimer::singleShot(0, this, [this] { updateRange(); });
                break;
            }
        });
        add("删除", "delete");
        int columns = tools.size() > 4 ? (tools.size()+1)/2 : tools.size();
        columns = qMin(columns, qMax(1,(screen()->availableGeometry().width()-16)/(px(76)+1)));
        for (int i=0;i<tools.size();++i)
            row->addWidget(tools[i],i/columns,i%columns);
        auto holder = new QWidgetAction(&menu);
        holder->setDefaultWidget(strip);
        menu.addAction(holder);
        auto bubble = list->itemWidget(item)->findChild<QWidget *>("bubble");
        auto anchor = bubble->mapToGlobal(QPoint(bubble->width()/2, 0));
        auto area = bubble->screen()->availableGeometry();
        auto size = menu.sizeHint();
        QPainterPath shape;
        shape.addRoundedRect(QRectF(QPointF(0,0),size),15,15);
        menu.setMask(QRegion(shape.toFillPolygon().toPolygon()));
        int y = anchor.y() - size.height() - 8;
        if (y < area.top()) y = anchor.y() + bubble->height() + 8;
        y = qBound(area.top(),y,qMax(area.top(),area.bottom()-size.height()+1));
        menu.exec(QPoint(qBound(area.left()+6,anchor.x()-size.width()/2,
                                qMax(area.left()+6,area.right()-size.width()-5)),y));
    });
    connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        auto m=item->data(256).toJsonObject();
        if (!multi && isPhoto(m)) {
            auto bubble=list->itemWidget(item)->findChild<QWidget *>("bubble");
            if (bubble && bubble->rect().contains(bubble->mapFromGlobal(QCursor::pos()))) localAction("view",m);
        }
        if (multi && !(QApplication::mouseButtons() & Qt::RightButton))
            item->setSelected(!item->isSelected());
    });
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (multi) return;
        auto m = item->data(256).toJsonObject();
        if (m["name"].toString().isEmpty()) act("copy", m);
        else if (m.contains("source") && !isPhoto(m)) localAction("open", m);
    });
    connect(list, &QListWidget::itemSelectionChanged, this, [=, this] {
        bool canReceive = false, canSave = false, transferring = false;
        for (int i = 0; i < list->count(); ++i) {
            auto item = list->item(i);
            auto row = list->itemWidget(item);
            auto bubble = row ? row->findChild<QWidget *>("bubble") : nullptr;
            if (bubble && bubble->property("chosen").toBool() != item->isSelected()) {
                bubble->setProperty("chosen", item->isSelected());
                bubble->style()->unpolish(bubble);
                bubble->style()->polish(bubble);
                bubble->update();
            }
            if (!item->isSelected()) continue;
            auto m = item->data(256).toJsonObject();
            canReceive |= !m["name"].toString().isEmpty() && !m.contains("source") && !m.contains("progress");
            canSave |= m["name"].toString().isEmpty() || m.contains("source");
            transferring |= m.contains("progress");
        }
        receive->setVisible(canReceive);
        save->setVisible(canSave);
        cancel->setVisible(transferring);
    });
}
