#include "view.hpp"
#include <QNetworkDatagram>
void Window::pair() {
    QDialog d(this);
    d.setWindowTitle("局域网配对");
    d.setMinimumWidth(400);
    auto box = new QVBoxLayout(&d);
    QStringList hosts;
    for (auto a : QNetworkInterface::allAddresses())
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            hosts << a.toString();
    if (int n = state["pending"].toInt(); n > 0)
        box->addWidget(new QLabel(Text("连接后发送 %1 条待投递消息").arg(n)));
    auto password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    password->setPlaceholderText("相同密码（8–128 字节）");
    box->addWidget(password);
    auto ip = new QLineEdit;
    ip->setPlaceholderText("对端 IP（可选）");
    auto local = new QLabel("本机  " + hosts.join("   "));
    local->setWordWrap(true);
    button(box, "手动连接", [=] {
        ip->setVisible(ip->isHidden());
        local->setVisible(!ip->isHidden());
        if (ip->isHidden())
            ip->clear();
    });
    box->addWidget(local);
    box->addWidget(ip);
    local->hide();
    ip->hide();
    password->setFocus();
    auto error = new QLabel("密码需 8–128 字节，英文或数字至少 8 位");
    error->setStyleSheet("color:#ad382e;font-size:13px");
    error->hide();
    box->addWidget(error);
    connect(password, &QLineEdit::textEdited, error, &QWidget::hide);
    auto start = button(box, "开始配对", [&] {
        auto bytes = password->text().toUtf8().size();
        if (bytes < 8 || bytes > 128) {
            error->show();
            password->setFocus();
            return;
        }
        d.accept();
    });
    start->setObjectName("primary");
    start->setDefault(true);
    if (d.exec() == QDialog::Accepted) {
        info->setText("正在配对…");
        submit({{"op", "pair"}, {"ip", ip->text().trimmed()}, {"password", password->text()}});
    }
}
void Window::attach() {
    for (auto file : QFileDialog::getOpenFileNames(this, "选择文件")) {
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
}
void Window::act(Text op) {
    QList<Obj> todo;
    for (auto item : list->selectedItems())
        todo << item->data(256).toJsonObject();
    if (todo.isEmpty()) {
        info->setText("请选择消息 · 按 Ctrl 或 Shift 多选");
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
