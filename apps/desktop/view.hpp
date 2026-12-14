#pragma once
#include "runtime.hpp"
#include <QApplication>
#include <QBoxLayout>
#include <QClipboard>
#include <QDialog>
#include <QFileDialog>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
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
class Window : public QWidget {
    Runtime runtime;
    QSettings settings;
    void setupTray(QHBoxLayout *bar);
    void closeEvent(QCloseEvent *event) override;
    QLabel *info = new QLabel;
    QListWidget *list = new QListWidget;
    QLineEdit *input = new QLineEdit;
    QPushButton *older, *pairButton;
    Obj state;
    void pair(Text ip = {});
    void editCode(Text ip = {}, bool unavailable = false);
    void startPair(Text code, Text ip);
    void render(Obj s);
    void attach();
    void act(Text op);
    void submit(Obj j) { runtime.submit(QJsonDocument(j).toJson(QJsonDocument::Compact).toStdString()); }

  public:
    void restore();
    explicit Window(Text root);
};
