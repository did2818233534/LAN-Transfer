#include "view.hpp"
Window::Window(Text home) : runtime(home.toStdString()) {
    setWindowTitle("近传 · Near");
    resize(680, 780);
    setMinimumSize(520, 480);
    setStyleSheet(R"(
 QWidget { font-size:15px;color:#193735;background:#eff4f4; }
 QPushButton { background:white;border:1px solid #dae5e4;padding:9px 15px;border-radius:10px; }
 QPushButton:hover { background:#dcf1ee; }
 QPushButton#primary { background:#11665f;color:white;border:none;font-weight:bold; }
 QPushButton#primary:hover { background:#147b71; }
 QLineEdit { background:white;border:1px solid #dce5e4;padding:11px;border-radius:10px; }
 QLineEdit:focus { border:1px solid #269886; }
 QListWidget { border:none; outline:none; }
 QListWidget::item:selected { background:#9ad6ee; border-radius:12px; }
 QMenu::item {padding:8px 18px;}
 QMenu::item:selected { background:#caf0dd; }
 )");
    auto v = new QVBoxLayout(this);
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(9);
    auto row = [&] {
        auto h = new QHBoxLayout;
        v->addLayout(h);
        return h;
    };
    auto h = row();
    auto title = new QLabel("近传  NEAR");
    title->setStyleSheet("font-size:22px;font-weight:bold");
    h->addWidget(title);
    h->addStretch();
    button(h, "断开", [this] { submit({{"op", "stop"}}); });
    button(h, "设备配对", [this] { pair(); })->setObjectName("primary");
    info->setTextFormat(Qt::PlainText);
    info->setWordWrap(true);
    info->setStyleSheet("color:#397369");
    v->addWidget(info);
    older = button(row(), "查看更早的消息", [this] { submit({{"op", "older"}}); });
    older->hide();
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setSpacing(3);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    v->addWidget(list);
    connect(list, &QListWidget::customContextMenuRequested, this, [this](QPoint p) {
        QMenu menu(this);
        for (auto op : {"get", "forward", "save", "copy", "cancel", "delete"}) {
            QMap<Text, Text> names = {{"get", "接收"},      {"forward", "发回"},    {"save", "另存为"},
                                      {"copy", "复制文本"}, {"cancel", "取消传输"}, {"delete", "删除"}};
            menu.addAction(names[op], this, [this, op] { act(op); });
        }
        menu.exec(list->mapToGlobal(p));
    });
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        auto m = it->data(256).toJsonObject();
        act(m["name"].toString().isEmpty() ? "copy" : m.contains("source") ? "save" : "get");
    });
    h = row();
    button(h, "接收", [this] { act("get"); });
    button(h, "发回", [this] { act("forward"); });
    button(h, "另存为", [this] { act("save"); });
    button(h, "取消传输", [this] { act("cancel"); });
    h->addStretch();
    button(h, "删除", [this] { act("delete"); });
    h = row();
    button(h, "＋ 文件", [this] { attach(); });
    input->setMaxLength(65536);
    input->setPlaceholderText("输入消息，回车发送");
    h->addWidget(input, 1);
    auto post = [this] {
        auto text = input->text();
        if (text.isEmpty())
            return;
        if (text.toUtf8().size() > 65536) {
            info->setText("消息超过 64 KiB");
            return;
        }
        submit({{"op", "post"}, {"text", text}});
        input->clear();
    };
    button(h, "发送", post)->setObjectName("primary");
    connect(input, &QLineEdit::returnPressed, this, post);
    auto timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        auto s = runtime.take();
        if (!s.empty())
            render(QJsonDocument::fromJson(QByteArray::fromStdString(s)).object());
    });
    timer->start(80);
}
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Near");
    Text root = qEnvironmentVariable("NEAR_HOME",
                                     QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    QDir().mkpath(root);
    QLockFile guard(root + "/near.lock");
    if (!guard.tryLock()) {
        QMessageBox::warning(nullptr, "近传", "已有实例或目录不可写");
        return 1;
    }
    Window w(root);
    w.show();
    if (app.arguments().contains("--smoke"))
        QTimer::singleShot(900, &app, &QApplication::quit);
    return app.exec();
}
