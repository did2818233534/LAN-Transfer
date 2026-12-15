#include "view.hpp"
#include <QMouseEvent>
#include <QPainter>
#include <QWindow>

namespace {
enum class Command { Minimize, Maximize, Close };
class CaptionButton final : public QAbstractButton {
    Command command;
public:
    CaptionButton(Command cmd, QWidget *parent) : QAbstractButton(parent),command(cmd) {
        setFixedSize(40,36);
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_Hover);
        connect(this,&QAbstractButton::clicked,this,[this] {
            auto w=window();
            if (command==Command::Close) w->close();
            else if (command==Command::Minimize) w->showMinimized();
            else if (w->isMaximized()) w->showNormal();
            else w->showMaximized();
        });
        updateLabel();
    }
    void updateLabel() {
        QString label=command==Command::Close ? "关闭" : command==Command::Minimize ? "最小化" :
            window()->isMaximized() ? "还原" : "最大化";
        setAccessibleName(label);
        setToolTip(label);
        update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        bool hover=underMouse() || isDown();
        bool close=command==Command::Close;
        if (hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(close ? QColor(isDown()?"#b92737":"#d83c4a") :
                QColor(themed(isDown()?"#ced9e1":"#eaf0f4")));
            p.drawRoundedRect(rect().adjusted(2,3,-2,-3),7,7);
        }
        QColor ink=hover && close ? Qt::white : QColor(themed("#284450"));
        if (!window()->isActiveWindow() && !hover) ink.setAlpha(155);
        p.setPen(QPen(ink,1.4,Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));
        p.setBrush(Qt::NoBrush);
        p.translate(width()/2.,height()/2.);
        if (command==Command::Minimize) p.drawLine(-5,4,5,4);
        else if (close) {
            p.drawLine(-5,-5,5,5);
            p.drawLine(-5,5,5,-5);
        } else if (window()->isMaximized()) {
            p.drawRect(QRectF(-2,-5,7,7));
            p.drawPolyline(QPolygonF{{-5,-2},{-5,5},{2,5}});
        } else p.drawRect(QRectF(-5,-5,10,10));
    }
};

class TitleBar final : public QFrame {
    QPoint press;
    bool dragging=false;
public:
    explicit TitleBar(QWidget *owner):QFrame(owner) {
        setObjectName("titleBar");
        auto bar=new QHBoxLayout(this);
        bar->setContentsMargins(14,0,4,0);
        bar->setSpacing(0);
        auto icon=new QLabel;
        icon->setPixmap(owner->windowIcon().pixmap(19,19));
        bar->addWidget(icon);
        bar->addSpacing(8);
        bar->addWidget(new QLabel(owner->windowTitle()));
        bar->addStretch();
        for(auto cmd:{Command::Minimize,Command::Maximize,Command::Close})
            bar->addWidget(new CaptionButton(cmd,this));
    }
    void mousePressEvent(QMouseEvent *e) override {
        dragging=e->button()==Qt::LeftButton;
        press=e->globalPosition().toPoint();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (dragging && (e->buttons() & Qt::LeftButton) &&
            (e->globalPosition().toPoint()-press).manhattanLength()>=QApplication::startDragDistance()) {
            dragging=false;
            window()->windowHandle()->startSystemMove();
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        dragging=false;
        if(e->button()!=Qt::LeftButton) return;
        if(window()->isMaximized()) window()->showNormal();
        else window()->showMaximized();
    }
};
Qt::Edges resizeEdges(QPoint pos,QSize size) {
    Qt::Edges edges;
    if(pos.x()<5) edges|=Qt::LeftEdge;
    if(pos.x()>=size.width()-5) edges|=Qt::RightEdge;
    if(pos.y()<5) edges|=Qt::TopEdge;
    if(pos.y()>=size.height()-5) edges|=Qt::BottomEdge;
    return edges;
}
}

void Window::setupTitle(QVBoxLayout *layout) {
    setWindowFlag(Qt::FramelessWindowHint);
    setMouseTracking(true);
    setAttribute(Qt::WA_Hover);
    installEventFilter(this);
    layout->setContentsMargins(5,5,5,5);
    layout->addWidget(new TitleBar(this));
}

void Window::changeEvent(QEvent *event) {
    QWidget::changeEvent(event);
    if(event->type()==QEvent::WindowStateChange && layout()) {
        int edge=isMaximized() || isFullScreen() ? 0 : 5;
        layout()->setContentsMargins(edge,edge,edge,edge);
        for(auto b:findChildren<QAbstractButton *>())
            if(auto caption=dynamic_cast<CaptionButton *>(b)) caption->updateLabel();
    }
}

void Window::mousePressEvent(QMouseEvent *e) {
    auto edges=resizeEdges(e->position().toPoint(),size());
    if(!isMaximized() && edges && e->button()==Qt::LeftButton && windowHandle()->startSystemResize(edges)) return;
    QWidget::mousePressEvent(e);
}

void Window::mouseMoveEvent(QMouseEvent *e) {
    auto edges=resizeEdges(e->position().toPoint(),size());
    if(isMaximized() || !edges) unsetCursor();
    else if (edges== (Qt::LeftEdge|Qt::TopEdge) || edges==(Qt::RightEdge|Qt::BottomEdge)) setCursor(Qt::SizeFDiagCursor);
    else if (edges==(Qt::RightEdge|Qt::TopEdge) || edges==(Qt::LeftEdge|Qt::BottomEdge)) setCursor(Qt::SizeBDiagCursor);
    else setCursor(edges & (Qt::TopEdge|Qt::BottomEdge) ? Qt::SizeVerCursor : Qt::SizeHorCursor);
}
