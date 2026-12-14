#pragma once
#include "view.hpp"
#include <QPainterPath>
#include <QResizeEvent>

// The dimmer belongs to the chat window. The dialog owns its own outline
// even under window managers that do not draw any decorations.
class Panel final : public QDialog {
    QFrame shade;
    void resizeEvent(QResizeEvent *e) override {
        QDialog::resizeEvent(e);
        QPainterPath path;
        path.addRoundedRect(rect(),18,18);
        setMask(QRegion(path.toFillPolygon().toPolygon()));
    }
public:
    QVBoxLayout *body;
    Panel(QWidget *parent, Text title, int width) :
        QDialog(parent,Qt::Dialog|Qt::FramelessWindowHint), shade(parent) {
        setWindowTitle(title);
        setObjectName("panel");
        setFixedWidth(width);
        shade.setStyleSheet("background:rgba(4,12,20,120);border:none;");
        shade.setGeometry(parent->rect());
        shade.show();
        shade.raise();
        body=new QVBoxLayout(this);
        body->setContentsMargins(24,19,24,24);
        body->setSpacing(14);
        auto header=new QHBoxLayout;
        body->addLayout(header);
        auto heading=new QLabel(title);
        heading->setObjectName("heading");
        header->addWidget(heading,1);
        auto close=button(header,"×",[this]{ reject(); });
        close->setObjectName("dismiss");
        close->setAccessibleName("关闭");
        close->setFixedSize(30,30);
        close->setAutoDefault(false);
        close->setCursor(Qt::PointingHandCursor);
    }
    void rule() {
        auto line=new QFrame;
        line->setObjectName("rule");
        line->setFixedHeight(1);
        body->addWidget(line);
    }
};
