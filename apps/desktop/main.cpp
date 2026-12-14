#include "view.hpp"
Window::Window(Text home) : runtime(home.toStdString()), settings(home + "/desktop.ini", QSettings::IniFormat) {
    setWindowTitle("互传");
    resize(680, 780);
    setMinimumSize(520, 480);
    setStyleSheet(R"(
 QWidget { font-size:15px;color:#193735;background:#f3f6f9; }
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
    info->setTextFormat(Qt::PlainText);
    info->setWordWrap(true);
    info->setStyleSheet("color:#306960;font-weight:600");
    h->addWidget(info, 1);
    pairButton = button(h, "配对", [this] {
        if (state["active"].toBool())
            submit({{"op", "stop"}});
        else
            pair();
    });
    pairButton->setObjectName("primary");
    setupTray(h);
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
            QMap<Text, Text> names = {{"get", "接收"},      {"forward", "转发"},    {"save", "另存为"},
                                      {"copy", "复制文本"}, {"cancel", "取消传输"}, {"delete", "删除"}};
            menu.addAction(names[op], this, [this, op] { act(op); });
        }
        menu.exec(list->mapToGlobal(p));
    });
    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        auto m = it->data(256).toJsonObject();
        act(m["name"].toString().isEmpty() ? "copy" : m.contains("source") ? "save" : "get");
    });
    auto actions = new QWidget;
    auto toolbar = new QHBoxLayout(actions);
    toolbar->setContentsMargins(0, 0, 0, 0);
    toolbar->setSpacing(5);
    auto receive = button(toolbar, "接收", [this] { act("get"); });
    button(toolbar, "转发", [this] { act("forward"); });
    auto save = button(toolbar, "另存为", [this] { act("save"); });
    auto cancel = button(toolbar, "取消传输", [this] { act("cancel"); });
    toolbar->addStretch();
    button(toolbar, "删除", [this] { act("delete"); });
    v->addWidget(actions);
    actions->hide();
    connect(list, &QListWidget::itemSelectionChanged, this, [=, this] {
        bool canReceive = false, canSave = false, transferring = false;
        for (auto item : list->selectedItems()) {
            auto m = item->data(256).toJsonObject();
            canReceive |= !m["name"].toString().isEmpty() && !m.contains("source") && !m.contains("progress");
            canSave |= m["name"].toString().isEmpty() || m.contains("source");
            transferring |= m.contains("progress");
        }
        receive->setVisible(canReceive);
        save->setVisible(canSave);
        cancel->setVisible(transferring);
        actions->setVisible(!list->selectedItems().isEmpty());
    });
    h = row();
    button(h, "＋ 文件", [this] { attach(); });
    input->setMaxLength(65536);
    input->setPlaceholderText("输入消息");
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
    if (!settings.contains("profile") && !qApp->arguments().contains("--smoke"))
        QTimer::singleShot(0, this, [this] { editCode(); });
}
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Near");
    app.setDesktopFileName("near");
    app.setApplicationDisplayName("互传");
    app.setWindowIcon(QIcon(":/packaging/linux/near-chat.svg"));
    Text root = qEnvironmentVariable("NEAR_HOME",
                                     QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    QDir().mkpath(root);
    QLockFile guard(root + "/near.lock");
    auto name = "near-" + QCryptographicHash::hash(QDir(root).canonicalPath().toUtf8(),
                                                 QCryptographicHash::Sha256).toHex().left(32);
    if (!guard.tryLock()) {
        QLocalSocket client;
        client.connectToServer(name);
        if (client.waitForConnected(500))
            return 0;
        QMessageBox::warning(nullptr, "互传", "已有实例或目录不可写");
        return 1;
    }
    Window w(root);
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(name);
    QObject::connect(&server, &QLocalServer::newConnection, &w, [&] {
        while (auto client = server.nextPendingConnection())
            client->deleteLater();
        w.restore();
    });
    server.listen(name);
    w.show();
    if (app.arguments().contains("--smoke"))
        QTimer::singleShot(900, &app, &QApplication::quit);
    return app.exec();
}
