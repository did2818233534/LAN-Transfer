#pragma once
#include "view.hpp"
#include <QPainterPath>

inline void stylePopup(QMenu &menu) {
    menu.setAttribute(Qt::WA_TranslucentBackground);
    menu.setStyleSheet(themed(R"(
        QMenu {background:#ffffff;border:1px solid #9baebc;border-radius:13px;padding:6px;}
        QMenu::item {padding:9px 14px 9px 10px;border-radius:8px;}
        QMenu::item:selected {background:#dcf1ee;color:#086958;}
        QMenu::icon {padding-left:9px;padding-right:6px;}
        QMenu::separator {height:1px;background:#dbe3ea;margin:5px 10px;}
    )"));
    QPainterPath outline;
    outline.addRoundedRect(QRectF(QPointF(),menu.sizeHint()),13,13);
    menu.setMask(QRegion(outline.toFillPolygon().toPolygon()));
}
