#include "view.hpp"
#include <QNetworkDatagram>
void Window::attach(bool images) {
    QStringList patterns;
    for (auto format : QImageReader::supportedImageFormats()) patterns << "*." + Text::fromLatin1(format);
    auto filter = images ? "图片 (" + patterns.join(" ") + ")" : Text();
    for (auto file : QFileDialog::getOpenFileNames(this, images ? "选择图片" : "选择文件", {}, filter))
        sendFile(file);
}

void Window::sendFile(const QString &file) {
    QFileInfo f(file);
    Obj m{{"op", "post"}, {"name", f.fileName()}, {"source", f.absoluteFilePath()}, {"size", f.size()}};
    QImageReader r(file);
    r.setAutoTransform(true);
    if (r.size().isValid()) {
        r.setScaledSize(r.size().scaled(256, 256, Qt::KeepAspectRatio));
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        if (r.read().save(&buf, "JPEG", 75) && buf.size() <= 65536)
            m["thumb"] = Text::fromLatin1(buf.data().toBase64());
    }
    submit(m);
}
void Window::act(Text op, Obj single) {
    QList<Obj> todo;
    if (!single.isEmpty()) todo << single;
    else for (auto item : list->selectedItems())
        todo << item->data(256).toJsonObject();
    if (todo.isEmpty()) {
        info->setText("请先选择消息");
        return;
    }
    if (op == "delete" &&
        QMessageBox::question(this, "删除", "删除所选本机记录及私有副本？") != QMessageBox::Yes)
        return;
    Text dir;
    if (op == "save") {
        dir = QFileDialog::getExistingDirectory(this, "选择导出文件夹");
        if (dir.isEmpty())
            return;
    }
    QStringList lines;
    int failed = 0;
    for (auto m : todo) {
        Text id = m["id"].toString(), n = m["name"].toString();
        if (op == "copy") {
            lines << m["text"].toString();
            continue;
        }
        if (op != "save") {
            submit({{"op", op}, {"id", id}});
            continue;
        }
        auto base = n.isEmpty() ? id.left(8) + ".txt" : n;
        base.replace(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f])"), "_");
        if (base == "." || base == "..")
            base = id.left(8) + ".bin";
        Text dest = dir + "/" + base;
        if (QFileInfo::exists(dest))
            dest = dir + "/" + id.left(8) + "-" + base;
        if (n.isEmpty()) {
            QFile file(dest);
            auto b = m["text"].toString().toUtf8();
            if (!file.open(QFile::NewOnly | QFile::WriteOnly) || file.write(b) != b.size() || !file.flush())
                failed++;
        } else if (!m.contains("source") || !QFile::copy(m["source"].toString(), dest))
            failed++;
    }
    if (op == "copy")
        QApplication::clipboard()->setText(lines.join("\n"));
    if (op == "save")
        info->setText(Text("已导出 %1 项 · 未接收或失败 %2 项").arg(todo.size() - failed).arg(failed));
}
