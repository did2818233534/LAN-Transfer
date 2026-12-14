#include "view.hpp"
void Window::render(Obj s) {
    state = s;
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
    for (auto value : rows) {
        auto m = value.toObject();
        auto id = m["id"].toString();
        bool mine = m["mine"].toBool();
        auto item = new QListWidgetItem(list);
        item->setData(256, m);
        auto line = new QWidget;
        auto h = new QHBoxLayout(line);
        h->setContentsMargins(1, 1, 1, 1);
        if (mine)
            h->addStretch();
        auto bubble = new QWidget;
        auto color = mine ? "#cff3e6" : "#ffffff";
        bubble->setStyleSheet(Text("background:%1;border-radius:13px").arg(color));
        auto v = new QVBoxLayout(bubble);
        v->setContentsMargins(16, 11, 16, 10);
        auto label = [&](Text t, int size, Text ink) {
            auto l = new QLabel(t);
            l->setTextFormat(Qt::PlainText);
            l->setWordWrap(true);
            l->setMaximumWidth(qMax(280, int(width() * 0.65)));
            l->setStyleSheet(Text("color:%1;font-size:%2px").arg(ink).arg(size));
            v->addWidget(l);
            return l;
        };
        Text name = m["name"].toString();
        if (name.isEmpty())
            label(m["text"].toString(), 16, "#132b30");
        else {
            QByteArray bytes = QByteArray::fromBase64(m["thumb"].toString().toLatin1());
            QBuffer b(&bytes);
            b.open(QIODevice::ReadOnly);
            QImageReader r(&b, "JPEG");
            auto size = r.size();
            if (size.isValid() && size.width() <= 256 && size.height() <= 256) {
                auto p = QPixmap::fromImage(r.read());
                if (!p.isNull())
                    label("", 14, "#000")
                        ->setPixmap(p.scaled(200, 175, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            } else {
                Text ext = QFileInfo(name).suffix().toUpper();
                if (ext == "DOC" || ext == "DOCX")
                    ext = "Word";
                if (ext == "XLSX" || ext == "XLS")
                    ext = "Excel";
                if (ext == "PPTX")
                    ext = "PPT";
                label(ext.isEmpty() ? "FILE" : ext.left(10), 13, "#fff")
                    ->setStyleSheet(
                        "background:#3567ab;color:white;padding:5px;border-radius:5px;font-weight:bold");
            }
            label(name, 16, "#163739");
            Text action = m.contains("progress")  ? Text("传输 %1%").arg(m["progress"].toInt())
                          : !m.contains("source") ? "双击接收"
                          : mine && m["size"].toInteger() > 104857600 ? "引用原件"
                                                                      : "已保存";
            label(QLocale().formattedDataSize(m["size"].toInteger()) + "   ·   " + action, 13, "#146d65");
        }
        Text tag = mine ? (m["pending"].toBool() ? "待投递" : "已送达") : "设备 " + m["peer"].toString().left(6);
        label(QDateTime::fromSecsSinceEpoch(m["time"].toInteger()).toString("MM/dd HH:mm") + "    " + tag, 12,
              "#53706c");
        h->addWidget(bubble);
        if (!mine)
            h->addStretch();
        line->setStyleSheet("background:transparent");
        line->setAttribute(Qt::WA_TransparentForMouseEvents);
        item->setSizeHint(line->sizeHint());
        list->setItemWidget(item, line);
        item->setSelected(selected.contains(id));
    }
    list->doItemsLayout();
    if (follow && (!rows.isEmpty() && previous != rows.last().toObject()["id"].toString()))
        list->scrollToBottom();
    else
        bottom->setValue(qMax(0, scroll + bottom->maximum() - last));
}
