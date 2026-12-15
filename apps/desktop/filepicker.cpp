#include "controls.hpp"
#include "popup.hpp"
#include <QScreen>
#include <QTreeView>
#include <QHeaderView>
#include <QDialogButtonBox>
#include <QSplitter>
#include <QStandardPaths>

#include <QToolButton>
#include <QStyledItemDelegate>

class LocationDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem *opt,const QModelIndex &index) const override {
        QStyledItemDelegate::initStyleOption(opt,index);
        static const QHash<QString,QString> labels={{"Desktop","桌面"},{"Downloads","下载"},
            {"Documents","文档"},{"Pictures","图片"}};
        if (opt->text==QDir::home().dirName()) opt->text="主目录";
        else opt->text=labels.value(opt->text,opt->text);
    }
};

void Window::attach(bool images) {
    auto key=images ? "lastPictureDir" : "lastFileDir";
    auto dir=settings.value(key).toString();
    if (dir.isEmpty() || !QDir(dir).exists())
        dir=QStandardPaths::writableLocation(images ? QStandardPaths::PicturesLocation : QStandardPaths::DownloadLocation);
    if (dir.isEmpty() || !QDir(dir).exists()) dir=QDir::homePath();
    QFileDialog picker(this,images ? "选择图片" : "选择文件",dir);
    picker.setOption(QFileDialog::DontUseNativeDialog);
    picker.setFileMode(QFileDialog::ExistingFiles);
    picker.setViewMode(QFileDialog::Detail);
    picker.setLabelText(QFileDialog::Accept,"添加");
    picker.setLabelText(QFileDialog::Reject,"取消");
    picker.setLabelText(QFileDialog::LookIn,"位置");
    picker.setLabelText(QFileDialog::FileName,"文件名");
    picker.setLabelText(QFileDialog::FileType,"类型");
    QStringList patterns;
    for (auto format:QImageReader::supportedImageFormats()) patterns<<"*."+Text::fromLatin1(format);
    picker.setNameFilter(images ? "图片 ("+patterns.join(" ")+")" : "所有文件 (*)");
    picker.setOption(QFileDialog::HideNameFilterDetails);
    QList<QUrl> places{QUrl("file:")};
    for (auto loc:{QStandardPaths::HomeLocation,QStandardPaths::DesktopLocation,QStandardPaths::DownloadLocation,
                   QStandardPaths::DocumentsLocation,QStandardPaths::PicturesLocation}) {
        auto path=QStandardPaths::writableLocation(loc);
        if (!path.isEmpty() && QDir(path).exists()) places<<QUrl::fromLocalFile(path);
    }
    picker.setSidebarUrls(places);
    if (auto placesView=picker.findChild<QListView *>("sidebar"))
        placesView->setItemDelegate(new LocationDelegate(placesView));
    const QHash<Text,Text> icons={{"backButton","back"},{"forwardButton","next"},
        {"toParentButton","up"},{"newFolderButton","newfolder"},{"listModeButton","grid"},
        {"detailModeButton","details"}};
    for (auto b:picker.findChildren<QToolButton *>()) {
        if (icons.contains(b->objectName())) b->setIcon(glyph(icons.value(b->objectName())));
    }
    picker.setStyleSheet(themed(R"(
        QFileDialog {background:#f1f5f8;border:1px solid #ced9e1;padding:5px;}
        QListView,QTreeView {background:#ffffff;alternate-background-color:#f6f8fa;border:1px solid #ced9e1;
            border-radius:10px;padding:5px;selection-background-color:#dcf1ee;selection-color:#086958;}
        QListView::item {padding:6px;}
        QTreeView::item {padding:6px 2px;}
        QHeaderView {background:#ffffff;border:0;}
        QSplitter::handle {background:transparent;width:8px;}
        QDialogButtonBox QPushButton {min-width:64px;}
        QDialogButtonBox QPushButton:disabled {background:#e4f5ef;color:#607482;}
        QAbstractItemView::item:selected {background:#dcf1ee;color:#086958;}
        QHeaderView::section {border:0;background:#ffffff;color:#607482;padding:7px;}
        QToolButton {border:0;padding:5px;border-radius:7px;}
        QToolButton:hover,QToolButton:checked {background:#dcf1ee;}
        QComboBox {background:#ffffff;border:1px solid #ced9e1;border-radius:8px;padding:6px;}
        QPushButton:default {background:#087e70;color:white;border:0;}
    )"));
    picker.resize(QSize(850,540).boundedTo(screen()->availableGeometry().size()*0.9));
    if (auto tree=picker.findChild<QTreeView *>("treeView")) {
        auto header=tree->header();
        header->setStretchLastSection(false);
        header->setSectionResizeMode(0,QHeaderView::Stretch);
        tree->setColumnWidth(1,105);
        tree->setColumnHidden(2,true);
        tree->setColumnWidth(3,190);
    }
    if (auto splitter=picker.findChild<QSplitter *>()) {
        splitter->setHandleWidth(10);
        splitter->setSizes({155,660});
    }
    if (auto buttons=picker.findChild<QDialogButtonBox *>())
        for (auto b:buttons->buttons()) b->setIcon(QIcon());
    if (picker.exec()!=QDialog::Accepted) return;
    settings.setValue(key,picker.directory().absolutePath());
    queueFiles(picker.selectedFiles());
}
