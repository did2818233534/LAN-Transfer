#include "view.hpp"

void Window::attach(bool images) {
    const auto key = images ? "lastPictureDir" : "lastFileDir";
    auto dir = settings.value(key).toString();
    if (dir.isEmpty() || !QDir(dir).exists())
        dir = QStandardPaths::writableLocation(images ? QStandardPaths::PicturesLocation
                                                     : QStandardPaths::DownloadLocation);
    if (dir.isEmpty() || !QDir(dir).exists()) dir = QDir::homePath();

    QString filter;
    if (images) {
        QStringList patterns;
        for (const auto &format : QImageReader::supportedImageFormats())
            patterns << "*." + QString::fromLatin1(format);
        filter = "图片 (" + patterns.join(" ") + ")";
    }
    QFileDialog picker(this, images ? "选择图片" : "选择文件", dir, filter);
    picker.setFileMode(QFileDialog::ExistingFiles);
    picker.setWindowModality(Qt::WindowModal);
    if (picker.exec() != QDialog::Accepted) return;
    const auto files = picker.selectedFiles();
    if (files.isEmpty()) return;
    settings.setValue(key, QFileInfo(files.first()).absolutePath());
    queueFiles(files);
}
