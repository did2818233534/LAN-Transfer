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
