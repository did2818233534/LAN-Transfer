#include "view.hpp"
#include "popup.hpp"
#include "controls.hpp"
#include <QDesktopServices>
#include <QPainter>
#include <QMouseEvent>
#include <QScreen>
#include <QWindow>
#include <QShortcut>
#include <filesystem>

namespace {
class PhotoCanvas final : public QWidget {
    QImage original;
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button()==Qt::LeftButton) window()->close();
        else QWidget::mouseReleaseEvent(event);
    }
    void paintEvent(QPaintEvent *) override {
        QRectF target(QPointF(), QSizeF(original.size()).scaled(QSizeF(size()), Qt::KeepAspectRatio));
        target.moveCenter(QRectF(rect()).center());
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(target, original);
    }

  public:
    explicit PhotoCanvas(const QImage &image) : original(image) {}
};


// The store uses extensionless IDs. Expose a named hard link for the OS
// without duplicating large files or breaking existing history.
QString namedPath(const Obj &m, bool remove) {
    namespace fs=std::filesystem;
    QFileInfo file(m["source"].toString());
    if (!file.isFile()) return {};
    auto id=m["id"].toString();
    if (file.fileName()!=id || file.isSymLink()) return file.canonicalFilePath();
    auto name=m["name"].toString();
    name.replace(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f])"),"_");
    if (name.isEmpty() || name=="." || name=="..") return {};
    QDir dir(file.absoluteFilePath()+".files");
    if (QFileInfo(dir.path()).isSymLink()) return {};
    auto path=dir.filePath(name);
    auto from=file.filesystemFilePath(), to=QFileInfo(path).filesystemFilePath();
    std::error_code ec;
    if (QFileInfo(path).isSymLink()) return {};
    if (!remove && !QFileInfo::exists(path)) {
        if (!dir.mkpath(".")) return {};
        fs::create_hard_link(from,to,ec);
        if (ec) return {};
    }
    if (!fs::equivalent(from,to,ec) || ec) return {};
    if (remove) {
        QFile::remove(path);
        QDir().rmdir(dir.path());
    }
    return path;
}
}

void Window::localAction(Text op,const Obj &m) {
    if (op=="view" || op=="copyImage") {
        QImageReader reader(m["source"].toString());
        reader.setAutoTransform(true);
        auto image=reader.read();
        if (image.isNull()) { info->setText("无法读取图片"); return; }
        auto copy=[image]{ QApplication::clipboard()->setImage(image); };
        if (op=="copyImage") { copy(); return; }
        previewImage(image,m["name"].toString());
        return;
    }
    auto path=namedPath(m,op=="delete");
    if (op=="delete") return;
    if (path.isEmpty()) { info->setText("无法访问文件，请尝试另存为"); return; }
    if (op=="copyFile") {
        auto data=new QMimeData;
        data->setUrls({QUrl::fromLocalFile(path)});
        QApplication::clipboard()->setMimeData(data);
    } else {
        if (op=="folder") path=QFileInfo(path).absolutePath();
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            info->setText("无法打开，请检查默认应用");
    }
}

void Window::previewImage(const QImage &image,const QString &title) {
    auto copy=[image]{ QApplication::clipboard()->setImage(image); };
    QDialog dialog(this);
    dialog.setWindowTitle(title);
    auto layout=new QVBoxLayout(&dialog);
    dialog.setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint);
    // Use the actual maximized client area in Qt logical units. Some
    // desktops report the work area in physical pixels under scaling.
    const auto display=screen();
    QRect area=display->availableGeometry().intersected(display->geometry());
    if (area.isEmpty()) area=display->geometry();
    if (isMaximized() || isFullScreen())
        area=QRect(mapToGlobal(QPoint()),size());
    dialog.setScreen(display);
    dialog.winId();
    const auto fitWindow=[&dialog,area,source=image.size()] {
        const auto margins=dialog.windowHandle()->frameMargins();
        const QSize room=area.marginsRemoved(margins).size();
        const QSize fit=source.scaled(room,Qt::KeepAspectRatio).expandedTo({1,1});
        dialog.setFixedSize(fit);
        dialog.move(area.topLeft()+QPoint((room.width()-fit.width())/2,(room.height()-fit.height())/2));
    };
    fitWindow();
    // X11 decorations can be measured only after the window manager maps the dialog.
    QTimer::singleShot(0,&dialog,fitWindow);
    QTimer::singleShot(100,&dialog,fitWindow);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    layout->addWidget(new PhotoCanvas(image),1);
    dialog.setContextMenuPolicy(Qt::CustomContextMenu);
    connect(&dialog,&QWidget::customContextMenuRequested,&dialog,[&dialog,copy](QPoint point) {
        QMenu menu(&dialog);
        menu.addAction(glyph("copy"),"复制图片\tCtrl+C",&dialog,copy);
        stylePopup(menu);
        menu.exec(dialog.mapToGlobal(point));
    });
    connect(new QShortcut(QKeySequence::Copy,&dialog),&QShortcut::activated,&dialog,copy);
    dialog.exec();
}
