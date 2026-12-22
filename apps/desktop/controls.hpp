#pragma once
#include <QBuffer>
#include "appearance.hpp"
#include <QImageReader>
#include <QIcon>
#include <QPushButton>
#include <QFile>
#include <QXmlStreamReader>
#include <QPainter>
#include <QIconEngine>

// Both clients use the same 24-unit VectorDrawable paths.
class ControlIcon final : public QIconEngine {
    QByteArray svg;
  public:
    explicit ControlIcon(const QString &name) {
        QFile f(":/controls/ic_" + name + ".xml");
        if (!f.open(QIODevice::ReadOnly)) return;
        QXmlStreamReader xml(&f);
        while (!xml.atEnd()) {
            if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != u"path") continue;
            auto attr = xml.attributes();
            svg = QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24">
                <path d="%1" fill="none" stroke="%2" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"/></svg>)")
                .arg(attr.value("android:pathData").toString(),attr.value("android:strokeColor").toString()).toUtf8();
        }
    }
    QIconEngine *clone() const override { return new ControlIcon(*this); }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode, QIcon::State) override {
        p->drawPixmap(rect, pixmap(rect.size()*p->device()->devicePixelRatioF(),QIcon::Normal,QIcon::Off));
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode, QIcon::State) override {
        auto data = svg;
        data.replace("#FFFFFFFF","#284450");
        if (darkMode()) data.replace("#284450","#dae5ed").replace("#C43D46","#ff929b");
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "svg");
        reader.setScaledSize(size);
        return QPixmap::fromImage(reader.read());
    }
};
inline QIcon glyph(const QString &name) { return QIcon(new ControlIcon(name)); }
inline void iconButton(QPushButton *button, QString icon, QString description) {
    button->setProperty("glyph",icon);
    button->setIcon(glyph(icon));
    button->setIconSize({22,22});
    button->setFixedSize(42,42);
    button->setObjectName(icon == "send" ? "send" : "icon");
    button->setToolTip(description);
    button->setAccessibleName(description);
}
