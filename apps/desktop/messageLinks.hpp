#pragma once
#include "appearance.hpp"
#include <QAbstractTextDocumentLayout>
#include <QDesktopServices>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QTextCursor>
#include <QTextDocument>
#include <QToolTip>
#include <QWidget>

// Format ranges in plain text. Never interpret received HTML or fetch resources.
class LinkedMessage final : public QWidget {
    QTextDocument doc;
    const bool &multi;
    QString pressed;

    QString link(QMouseEvent *event) const {
        if (multi) return {};
        return doc.documentLayout()->anchorAt(event->position());
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette.setColor(QPalette::Text,QColor(themed("#203943")));
        doc.documentLayout()->draw(&painter,context);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        setCursor(link(event).isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
        event->ignore();
    }
    void mousePressEvent(QMouseEvent *event) override {
        pressed=event->button()==Qt::LeftButton ? link(event) : QString();
        if (pressed.isEmpty()) event->ignore();
    }
    void mouseReleaseEvent(QMouseEvent *event) override {
        auto target=std::exchange(pressed,QString());
        if (target.isEmpty() || event->button()!=Qt::LeftButton || target!=link(event)) {
            event->ignore();
            return;
        }
        if (!QDesktopServices::openUrl(QUrl(target)))
            QToolTip::showText(event->globalPosition().toPoint(),"无法打开浏览器",this);
    }
public:
    LinkedMessage(QString text, int pixels, int maxWidth, const bool &selecting) : multi(selecting) {
        setMouseTracking(true);
        setAccessibleName(text);
        auto font=QApplication::font();
        font.setPixelSize(pixels);
        doc.setDefaultFont(font);
        doc.setDocumentMargin(0);
        doc.setPlainText(text);
        static const QRegularExpression pattern(
            R"rx((?i)(?<![a-z0-9_])(?:https?://|www\.)[^\s\p{Z}\p{Cc}<>"，。！？；：、【】（）《》“”‘’]+)rx");
        auto matches=pattern.globalMatch(doc.toPlainText());
        QTextCursor cursor(&doc);
        while (matches.hasNext()) {
            auto match=matches.next();
            auto raw=match.captured();
            while (!raw.isEmpty() && QStringLiteral(".,!?:;'").contains(raw.back())) raw.chop(1);
            if (raw.endsWith(')') && raw.count(')')>raw.count('(')) raw.chop(1);
            if (raw.endsWith(']') && !raw.contains('[')) raw.chop(1);
            QUrl url(raw.startsWith("www.",Qt::CaseInsensitive) ? "https://"+raw : raw);
            if (!url.isValid() || url.host().isEmpty() ||
                (url.scheme()!="http" && url.scheme()!="https")) continue;
            QTextCharFormat style;
            style.setAnchor(true);
            style.setAnchorHref(url.toString(QUrl::FullyEncoded));
            style.setForeground(QColor(darkMode() ? "#76BFFF" : "#075EB8"));
            style.setFontUnderline(true);
            cursor.setPosition(match.capturedStart());
            cursor.setPosition(match.capturedStart()+raw.size(),QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(style);
        }
        doc.setTextWidth(maxWidth);
        doc.setTextWidth(qMin(maxWidth,qCeil(doc.idealWidth())+1));
        setFixedSize(doc.size().toSize());
    }
};
