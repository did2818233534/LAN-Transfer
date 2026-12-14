#include "view.hpp"
#include <QStyle>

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
        list->clearSelection();
        actions->hide();
    };
    button(toolbar, "完成", finish);
    actions->setStyleSheet("QPushButton {padding:8px 9px;}");
    layout->addWidget(actions);
    actions->hide();
    connect(list, &QListWidget::customContextMenuRequested, this, [=, this](QPoint p) {
        auto item = list->itemAt(p);
        if (!item) return;
        auto m = item->data(256).toJsonObject();
        QMenu menu(this);
        auto add = [&](Text name, Text op) {
            menu.addAction(name, this, [this, op, m] { act(op, m); });
        };
        bool text = m["name"].toString().isEmpty();
        if (text) add("复制文本", "copy");
        if (m.contains("progress")) add("取消传输", "cancel");
        else if (!text && !m.contains("source")) add("下载", "get");
        if (text || m.contains("source")) {
            add("转发", "forward");
            add("另存为", "save");
        }
        menu.addSeparator();
        if (multi) menu.addAction("退出多选", this, finish);
        else menu.addAction("多选", this, [this, actions, m] {
            // The timeline can refresh while the popup is open.
            for (int i = 0; i < list->count(); ++i) {
                auto row = list->item(i);
                if (row->data(256).toJsonObject()["id"] != m["id"]) continue;
                multi = true;
                row->setSelected(true);
                actions->show();
                break;
            }
        });
        add("删除", "delete");
        menu.exec(list->viewport()->mapToGlobal(p));
    });
    connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (multi && !(QApplication::mouseButtons() & Qt::RightButton))
            item->setSelected(!item->isSelected());
    });
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (multi) return;
        auto m = item->data(256).toJsonObject();
        if (m["name"].toString().isEmpty()) act("copy", m);
        else if (m.contains("source")) act("save", m);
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
