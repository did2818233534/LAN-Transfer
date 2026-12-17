#include "view.hpp"
#include <QDesktopServices>
#include <QScreen>
#include <QShortcut>
#include <filesystem>

namespace {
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
        QDialog dialog(this);
        dialog.setWindowTitle(m["name"].toString());
        auto layout=new QVBoxLayout(&dialog);
        auto photo=new QLabel;
        auto bounds=screen()->availableGeometry().size()*0.8;
        auto pixmap=QPixmap::fromImage(image);
        if (image.width()>bounds.width() || image.height()>bounds.height())
            pixmap=pixmap.scaled(bounds,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        photo->setPixmap(pixmap);
        photo->setAlignment(Qt::AlignCenter);
        layout->addWidget(photo);
        auto row=new QHBoxLayout;
        layout->addLayout(row);
        row->addStretch();
        button(row,"复制图片",copy);
        connect(new QShortcut(QKeySequence::Copy,&dialog),&QShortcut::activated,&dialog,copy);
        dialog.exec();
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
