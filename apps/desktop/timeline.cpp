#include <QPainter>
#include <QPainterPath>
#include "messageLinks.hpp"
#include "conversationtime.hpp"
#include "view.hpp"
#include "fileicon.hpp"
static QString shortName(const QString &text, const QFontMetrics &fm, int width) {
    if (fm.horizontalAdvance(text) <= width) return text;
    auto stem = text.lastIndexOf('.');
    if (stem <= 0) stem = text.size();
    QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme, text);
    boundaries.setPosition(stem);
    for (int i = 0; i < 5 && boundaries.position() > 0; ++i)
        boundaries.toPreviousBoundary();
    int start = boundaries.position();
    while (start < text.size() && fm.horizontalAdvance("..." + text.mid(start)) > width)
        start = boundaries.toNextBoundary();
    const auto suffix = "..." + text.mid(start);
    boundaries.toStart();
    int end = 0;
    for (int n = boundaries.toNextBoundary(); n > 0 && n < start; n = boundaries.toNextBoundary()) {
        if (fm.horizontalAdvance(text.left(n) + suffix) > width) break;
        end = n;
    }
    return text.left(end) + suffix;
}

void Window::render(Obj s) {
    if (avatarButton && state["avatar"]!=s["avatar"])
        avatarButton->setIcon(QIcon(portrait(s["avatar"].toString(),36)));
    state = s;
    if (nameButton) refreshName();
    auto color = s["online"].toInt() ? "#10a47c" : s["active"].toBool() ? "#d69621" : "#92a0ab";
    indicator->setStyleSheet(themed(Text("background:%1;border-radius:5px;").arg(color)));
    info->setText(s["status"].toString());
    pairButton->setText(!s["active"].toBool() ? "配对" : s["peer"].toString().isEmpty() ? "取消" : "断开");
    older->setVisible(s["older"].toBool());
    QSet<Text> selected;
    for (auto it : list->selectedItems())
        selected << it->data(256).toJsonObject()["id"].toString();
    auto bottom = list->verticalScrollBar();
    int scroll = bottom->value(), last = bottom->maximum();
    bool follow = scroll >= last - 12;
    Text previous =
        list->count() ? list->item(list->count() - 1)->data(256).toJsonObject()["id"].toString() : "";
    list->clear();
    auto rows = s["rows"].toArray();
    qint64 previousTime = 0;
    const auto today = QDate::currentDate();
    for (auto value : rows) {
        auto m = value.toObject();
        auto id = m["id"].toString();
        bool mine = m["mine"].toBool();
        auto item = new QListWidgetItem(list);
        item->setData(256, m);
        auto line = new QWidget;
        auto stack = new QVBoxLayout(line);
        stack->setContentsMargins(0,0,0,0);
        stack->setSpacing(px(4));
        auto caption = [&](const Text &text, Qt::Alignment align) {
            auto l = new QLabel(text);
            l->setTextFormat(Qt::PlainText);
            l->setAlignment(align);
            l->setStyleSheet(themed(Text("color:#607482;font-size:%1px;background:transparent").arg(px(12))));
            stack->addWidget(l);
        };
        auto seconds = m["time"].toInteger();
        auto local = QDateTime::fromSecsSinceEpoch(seconds);
        auto stamp = conversationTime(local,previousTime,today);
        if (seconds>0) previousTime=seconds;
        if (!stamp.isEmpty()) caption(stamp,Qt::AlignCenter);
        Text tag = mine ? (m["pending"].toBool() ? "待投递" : "已送达") : "设备 " + m["peer"].toString().left(6);
        if (!mine) {
            auto custom=s["names"].toObject().value(m["peer"].toString()).toString();
            if (!custom.trimmed().isEmpty()) tag=custom;
            auto sender = new QHBoxLayout;
            sender->setSpacing(px(10));
            stack->addLayout(sender);
            auto photo = new QLabel;
            auto key=s["avatars"].toObject().value(m["peer"].toString()).toString();
            photo->setPixmap(portrait(key,px(40)));
            photo->setFixedSize(px(40),px(40));
            sender->addWidget(photo,0,Qt::AlignTop);
            stack = new QVBoxLayout;
            stack->setSpacing(px(4));
            sender->addLayout(stack,1);
            auto font=list->font();
            font.setPixelSize(px(12));
            caption(QFontMetrics(font).elidedText(tag,Qt::ElideRight,
                qMax(80,list->viewport()->width()-px(95))),Qt::AlignLeft);
        }
        auto h = new QHBoxLayout;
        stack->addLayout(h);
        h->setSpacing(0);
        h->setContentsMargins(1, 1, 1, 1);
        if (mine)
            h->addStretch();
        auto bubble = new QWidget;
        bool outgoingText = mine && m["name"].toString().isEmpty();
        auto color = outgoingText ? "#d7f5eb" : "#ffffff";
        bubble->setObjectName("bubble");

        bubble->setStyleSheet(themed(Text("QWidget#bubble {background:%1;border:1px solid %2;border-radius:12px;}"
                                   "QWidget#bubble[chosen=true] {border:2px solid #23b698;}"
                                   "QLabel {background:transparent;}")
                                   .arg(color, outgoingText ? "#a7decb" : "#ced9e1")));
        auto card = new QHBoxLayout(bubble);
        card->setContentsMargins(px(10), px(9), px(10), px(9));
        card->setSpacing(px(10));
        auto details = new QVBoxLayout;
        details->setSpacing(px(5));
        Text ink = "#203943";
        Text muted = "#607482";
        auto label = [&](Text t, int size, Text ink) {
            auto l = new QLabel(t);
            l->setTextFormat(Qt::PlainText);
            l->setWordWrap(true);
            l->setMaximumWidth(qMin(520, int(width() * 0.53)));
            l->setStyleSheet(themed(Text("color:%1;font-size:%2px").arg(ink).arg(px(size))));
            details->addWidget(l);
            return l;
        };
        Text name = m["name"].toString();
        if (name.isEmpty()) {
            auto text=m["text"].toString();
            if (text.contains("http",Qt::CaseInsensitive) || text.contains("www.",Qt::CaseInsensitive))
                details->addWidget(new LinkedMessage(text,px(16),qMin(520,int(width()*0.53)),multi));
            else label(text,16,ink);
        } else {
            QByteArray bytes = QByteArray::fromBase64(m["thumb"].toString().toLatin1());
            QBuffer b(&bytes);
            b.open(QIODevice::ReadOnly);
            QImageReader r(&b, "JPEG");
            auto size = bytes.isEmpty() ? QSize() : r.size();
            QPixmap preview;
            if (size.isValid() && size.width() <= 256 && size.height() <= 256)
                preview = QPixmap::fromImage(r.read());
            int iconWidth = px(36);
            int room = qMin(px(170), list->viewport()->width() - px(100));
            int cardWidth = room + iconWidth + card->spacing() + card->contentsMargins().left()*2 + 2;
            auto overlay = [&](QWidget *target) {
                if (mine || m.contains("source") || m.contains("progress")) return;
                auto download = new DownloadButton(target, px(27));
                download->setAccessibleName("下载 " + name);
                auto center = new QHBoxLayout(target);
                center->setContentsMargins(0,0,0,0);
                center->addWidget(download,0,Qt::AlignCenter);
                connect(download, &QAbstractButton::clicked, this, [this, id] {
                    if (!multi) submit({{"op", "get"}, {"id", id}});
                });
            };
            if (preview.isNull()) {
                auto title = label(name, 17, ink);
                title->setWordWrap(false);
                title->ensurePolished();
                auto fm = title->fontMetrics();
                bubble->setFixedWidth(cardWidth);
                title->setFixedWidth(room);
                if (fm.horizontalAdvance(name) > room) {
                    auto first = fm.elidedText(name, Qt::ElideRight, room);
                    if (first.endsWith(QChar(0x2026))) first.chop(1);
                    title->setText(first + "\n" + shortName(name.mid(first.size()), fm, room));
                }
                card->addLayout(details, 1);
                auto icon = new FileIcon(name);
                icon->setFixedSize(iconWidth, px(45));
                overlay(icon);
                card->addWidget(icon, 0, Qt::AlignVCenter);
                title->setToolTip(name);
                auto sizeText = QLocale().formattedDataSize(m["size"].toInteger());
                if (m.contains("progress")) sizeText += Text("  ·  %1%").arg(m["progress"].toInt());
                else if (mine && m["size"].toInteger() > 104857600) sizeText += "  ·  引用原件";
                label(sizeText, 14, muted)->setMaximumWidth(room);
            } else {
                bubble->setProperty("photo",true);
                bubble->setStyleSheet("QWidget#bubble {background:transparent;border:none;}"
                                      "QWidget#bubble[chosen=true] {border:2px solid #23b698;border-radius:12px;}");
                card->setContentsMargins(0,0,0,0);
                const auto size=preview.size().scaled(px(200),px(185),Qt::KeepAspectRatio).expandedTo({1,1});
                QPixmap image(size*devicePixelRatioF());
                image.setDevicePixelRatio(devicePixelRatioF());
                image.fill(Qt::transparent);
                QPainter painter(&image);
                painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
                QPainterPath path;
                path.addRoundedRect(QRectF(QPointF(),size),px(12),px(12));
                painter.setClipPath(path);
                painter.drawPixmap(QRect(QPoint(),size),preview);
                painter.end();
                auto photo=new QLabel;
                photo->setPixmap(image);
                photo->setAccessibleName(name);
                overlay(photo);
                details->addWidget(photo);
                card->addLayout(details);
            }
        }
        bubble->setToolTip(Qt::convertFromPlainText(local.toString("yyyy-MM-dd HH:mm:ss") + "    " + tag));
        if (mine && m["pending"].toBool() && !bubble->property("photo").toBool()) caption(tag,Qt::AlignRight);
        if (name.isEmpty()) card->addLayout(details);
        h->addWidget(bubble);
        if (!mine)
            h->addStretch();
        line->setStyleSheet(themed("background:transparent"));

        item->setSizeHint(line->sizeHint());
        list->setItemWidget(item, line);
        item->setSelected(selected.contains(id));
    }
    list->doItemsLayout();
    if (!multi && follow && (!rows.isEmpty() && previous != rows.last().toObject()["id"].toString()))
        list->scrollToBottom();
    else
        bottom->setValue(qMax(0, scroll + bottom->maximum() - last));
    updateRange();
}
