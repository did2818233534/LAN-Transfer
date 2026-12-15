#include "view.hpp"

namespace {
std::pair<int,int> interval(QListWidget *list, bool top) {
    auto viewport = list->viewport()->rect();
    int step = top ? 1 : -1;
    int target = top ? 0 : list->count()-1;
    while (auto row = list->item(target)) {
        if (list->visualItemRect(row).intersects(viewport)) break;
        target += step;
    }
    for (int anchor = target; auto item = list->item(anchor); anchor += step) {
        if (item->isSelected()) return std::minmax(anchor,target);
    }
    return {-1,-1};
}
}

void Window::setupRange(QVBoxLayout *layout) {
    for (int i = 0; i < 2; ++i) {
        auto bar = new QWidget;
        auto row = new QHBoxLayout(bar);
        row->setContentsMargins(16,2,16,2);
        auto divider = [&] {
            auto line = new QFrame;
            line->setFixedHeight(1);
            line->setStyleSheet(themed("border-top:1px dashed #75b8ad;"));
            row->addWidget(line,1);
        };
        divider();
        auto select = button(row, i ? "↑  选择到这里" : "↓  选择到这里", [this,i] {
            auto [low,high] = interval(list,i==0);
            if (low == high) return;
            QItemSelection block(list->model()->index(low,0), list->model()->index(high,0));
            list->selectionModel()->select(block,QItemSelectionModel::Select);
        });
        select->setStyleSheet(themed("QPushButton {background:transparent;color:#086958;border:none;padding:6px 16px;}"
                              "QPushButton:hover {background:#dcf1ee;}"));
        divider();
        rangeBars[i] = bar;
        layout->addWidget(bar);
        bar->hide();
        if (!i) layout->addWidget(list,1);
    }
    connect(list->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { updateRange(); });
    connect(list, &QListWidget::itemSelectionChanged, this, &Window::updateRange);
}

void Window::updateRange() {
    for (int i = 0; i < 2; ++i) {
        auto bar = rangeBars[i];
        if (!bar) continue;
        bool active = multi && list->count() > 1;
        bar->setVisible(active);
        if (!active) continue;
        auto [low,high] = interval(list,i==0);
        // Keep the viewport stable when a range becomes fully selected.
        bar->setFixedHeight(px(22)+16);
        for (auto child : bar->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly))
            child->setVisible(low != high);
    }
}
