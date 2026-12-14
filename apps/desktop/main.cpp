#include "view.hpp"
#include <QSystemTrayIcon>
#include "controls.hpp"
#include <QShortcut>
Window::Window(Text home) : runtime(home.toStdString()), settings(home + "/desktop.ini", QSettings::IniFormat) {
    setWindowTitle("互传");
    resize(680, 780);
    setMinimumSize(520, 480);
    zoom = qBound(80, settings.value("zoom", 100).toInt(), 150);
    qApp->setProperty("appearance", settings.value("appearance","auto"));
    theme();
    connect(qApp, &QApplication::paletteChanged, this, [this] {
        if (settings.value("appearance","auto") == "auto") {
            theme();
            if (!state.isEmpty()) render(state);
        }
    });
    resizeDelay.setSingleShot(true);
    connect(&resizeDelay, &QTimer::timeout, this, [this] {
        if (!state.isEmpty()) render(state);
    });
    list->viewport()->installEventFilter(this);
    auto shortcut = [this](Text key, int step) {
        connect(new QShortcut(QKeySequence(key), this), &QShortcut::activated, this,
                [this, step] { setZoom(step ? zoom + step : 100); });
    };
    shortcut("Ctrl++", 10);
    shortcut("Ctrl+=", 10);
    shortcut("Ctrl+-", -10);
    shortcut("Ctrl+0", 0);
    auto v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto bar = [&](Text name) {
        auto frame = new QFrame;
        frame->setObjectName(name);
        auto h = new QHBoxLayout(frame);
        h->setContentsMargins(14, 10, 14, 10);
        h->setSpacing(9);
        v->addWidget(frame);
        return h;
    };
    auto h = bar("header");
    h->addSpacing(5);
    indicator->setFixedSize(10,10);
    h->addWidget(indicator);
    info->setTextFormat(Qt::PlainText);
    info->setWordWrap(true);
    info->setObjectName("status");
    h->addWidget(info, 1);
    pairButton = button(h, "配对", [this] {
        if (state["active"].toBool())
            submit({{"op", "stop"}});
        else
            pair();
    });
    pairButton->setObjectName("pair");
    setupTray(h);
    older = button(v, "查看更早的消息", [this] { submit({{"op", "older"}}); });
    older->hide();
    list->setSelectionMode(QAbstractItemView::MultiSelection);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setSpacing(5);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    setupRange(v);
    selection(v);
    h = bar("compose");
    auto add = button(h, "", [] {});
    iconButton(add, "attach", "添加附件");
    auto picker = new QMenu(add);
    picker->addAction(glyph("photo"), "图片", this, [this] { attach(true); });
    picker->addAction(glyph("folder"), "文件", this, [this] { attach(false); });
    add->setMenu(picker);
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
    iconButton(button(h, "", post), "send", "发送");
    connect(input, &QLineEdit::returnPressed, this, post);
    auto timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        auto s = runtime.take();
        if (!s.empty())
            render(QJsonDocument::fromJson(QByteArray::fromStdString(s)).object());
    });
    timer->start(80);
    if (!qApp->arguments().contains("--smoke"))
        QTimer::singleShot(0, this, [this] { pair({},qApp->arguments().contains("--autostart")); });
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
        if (app.arguments().contains("--autostart")) return 0;
        QLocalSocket client;
        client.connectToServer(name);
        if (client.waitForConnected(500))
            return 0;
        QMessageBox::warning(nullptr, "互传", "已有实例或目录不可写");
        return 1;
    }
    // Check before Runtime creates the device identity. Existing profiles retain
    // their choice, including an absent login entry after opting out.
    const bool fresh = !QFile::exists(root+"/identity") && !QFile::exists(root+"/desktop.ini")
        && !QFile::exists(root+"/messages.db");
    if (app.arguments().contains("--first-login") && !fresh) return 0;
    if (fresh && !app.arguments().contains("--smoke") && !qEnvironmentVariableIsSet("NEAR_HOME"))
        initializeLoginDefault();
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
    if (!app.arguments().contains("--autostart") &&
        (!app.arguments().contains("--tray") || !QSystemTrayIcon::isSystemTrayAvailable()))
        w.showMaximized();
    if (app.arguments().contains("--smoke"))
        QTimer::singleShot(900, &app, &QApplication::quit);
    return app.exec();
}
