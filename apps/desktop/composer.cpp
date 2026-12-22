#include "controls.hpp"
#include "view.hpp"
void Window::setupComposer(QVBoxLayout *layout) {
    setupDrafts(layout);
    auto frame=new QFrame;
    frame->setObjectName("compose");
    frame->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    auto box=new QVBoxLayout(frame);
    box->setContentsMargins(16,7,16,12);
    box->setSpacing(3);
    layout->addWidget(frame);
    auto toolbar=new QHBoxLayout;
    toolbar->setSpacing(4);
    box->addLayout(toolbar);
    auto attachmentButton=[&](bool images) {
        auto action=button(toolbar,"",[this,images] {
            attach(images);
            input->setFocus();
        });
        iconButton(action,images ? "photo" : "folder",images ? "选择图片" : "选择文件");
        action->setFixedSize(34,34);
    };
    attachmentButton(true);
    attachmentButton(false);
    auto shot=new QPushButton;
    toolbar->addWidget(shot);
    iconButton(shot,"screenshot","通过 USB ADB 截取手机当前画面");
    shot->setFixedSize(34,34);
    connect(shot,&QPushButton::clicked,this,[this,shot]{ usbScreenshot(shot); });
    toolbar->addStretch();
    input->setObjectName("message");
    input->setPlaceholderText("输入消息");
    input->setTabChangesFocus(true);
    input->setFrameStyle(QFrame::NoFrame);
    input->document()->setDocumentMargin(3);
    box->addWidget(input);
    auto actions=new QHBoxLayout;
    actions->addStretch();
    sendButton=button(actions,"发送",[this]{ sendDrafts(); });
    sendButton->setObjectName("post");
    sendButton->setToolTip("Enter 发送，Shift+Enter 换行");
    box->addLayout(actions);
    connect(input,&QPlainTextEdit::textChanged,this,&Window::updateSendButton);
    updateSendButton();
    updateComposer();
}

void Window::updateSendButton() {
    if(sendButton) sendButton->setEnabled(drafts->count() || !input->document()->isEmpty());
}

void Window::updateComposer() {
    input->setFixedHeight(qBound(58,height()/8,px(152)));
}

void Window::usbScreenshot(QPushButton *action) {
    const auto adb=QStandardPaths::findExecutable("adb");
    if(adb.isEmpty()) {
        QMessageBox::information(this,"USB 截图","请安装 Android Platform Tools，并将 adb 加入 PATH。");
        return;
    }
    auto process=new QProcess(this);
    action->setEnabled(false);
    auto done=[this,process,action](bool success) {
        action->setEnabled(true);
        process->deleteLater();
        QImage frame;
        if(success && frame.loadFromData(process->readAllStandardOutput(),"PNG")) {
            previewImage(frame,"USB 手机截图");
            return;
        }
        const auto error=process->readAllStandardError();
        QMessageBox::information(this,"USB 截图",
            error.contains("unauthorized") ? "请在手机上允许这台电脑进行 USB 调试。" :
            error.contains("more than one") ? "请只连接一台 USB 调试设备。" :
            "截图失败，请检查 USB 数据线、手机调试授权和 adb 是否可用。");
    };
    connect(process,&QProcess::errorOccurred,this,[done](QProcess::ProcessError error) {
        if(error==QProcess::FailedToStart) done(false);
    });
    connect(process,&QProcess::finished,this,[done](int code,QProcess::ExitStatus status) {
        done(status==QProcess::NormalExit && code==0);
    });
    QTimer::singleShot(15000,process,[process] {
        if(process->state()!=QProcess::NotRunning) process->kill();
    });
    process->start(adb,{"-d","exec-out","screencap","-p"});
}
