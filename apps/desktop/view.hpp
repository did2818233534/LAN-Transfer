#pragma once
#include "runtime.hpp"
#include "appearance.hpp"
#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QDialog>
#include <QFileDialog>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QtCore>
#include <QtNetwork>
using Obj = QJsonObject;
using Text = QString;
inline QPushButton *button(QBoxLayout *bar, Text t, std::function<void()> fn) {
    auto b = new QPushButton(t);
    bar->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, b, std::move(fn));
    return b;
}
class MessageList : public QListWidget {
    // Only explicit multi-select actions may change the selection.
    QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex &, const QEvent *) const override {
        return QItemSelectionModel::NoUpdate;
    }
};
void initializeLoginDefault();

class Window : public QWidget {
    QTemporaryDir pastedImages;
    Runtime runtime;
    QSettings settings;
    QPixmap portrait(Text key, int side);
    void chooseAvatar();
    QPointer<QPushButton> avatarButton;
    QPointer<QPushButton> nameButton;
    void refreshName();
    void editDeviceName();
    void preferences();
    void addAutostart(QHBoxLayout *row);
    void setupTitle(QVBoxLayout *layout);
    void changeEvent(QEvent *event) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void setupTray(QHBoxLayout *bar);
    void closeEvent(QCloseEvent *event) override;
    QLabel *indicator = new QLabel;
    QLabel *info = new QLabel;
    QListWidget *list = new MessageList;
    QPlainTextEdit *input = new QPlainTextEdit;
    QPushButton *sendButton=nullptr;
    void setupComposer(QVBoxLayout *layout);
    void updateComposer();
    void updateSendButton();
    QPushButton *older, *pairButton;
    Obj state;
    void pair(Text ip = {}, bool quiet = false);
    void editCode(Text ip = {}, bool unavailable = false);
    void startPair(Text code, Text ip);
    void render(Obj s);
    void attach(bool images);
    void localAction(Text op, const Obj &message);
    void previewImage(const QImage &image,const QString &title);
    void usbScreenshot(QPushButton *action);
    void sendFile(const Text &file);
    QListWidget *drafts = new QListWidget;
    bool pasteFiles();
    void setupDrafts(QVBoxLayout *layout);
    void queueFiles(const QStringList &paths);
    void resizeDrafts();
    void sendDrafts();
    bool multi = false;
    int zoom = 100;
    int px(int size) const { return qRound(size * zoom / 100.); }
    QTimer resizeDelay;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void setZoom(int percent);
    void theme();
    QWidget *rangeBars[2]{};
    void setupRange(QVBoxLayout *layout);
    void updateRange();
    void selection(QVBoxLayout *layout);
    void act(Text op, Obj single = {});
    void submit(Obj j) { runtime.submit(QJsonDocument(j).toJson(QJsonDocument::Compact).toStdString()); }

  public:
    void restore();
    bool promptOnRestore=false;
    explicit Window(Text root);
};
