#include "controls.hpp"
#include "popup.hpp"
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
    auto add=new QPushButton;
    iconButton(add,"attach","添加附件");
    add->setFixedSize(34,34);
    toolbar->addWidget(add);
    connect(add,&QPushButton::clicked,this,[this,add] {
        QMenu menu(add);
        auto photo=menu.addAction(glyph("photo"),"选择图片");
        auto file=menu.addAction(glyph("folder"),"选择文件");
        stylePopup(menu);
        auto choice=menu.exec(add->mapToGlobal(QPoint(0,-menu.sizeHint().height()-6)));
        if (choice==photo || choice==file) attach(choice==photo);
        input->setFocus();
    });
    auto folder=button(toolbar,"",[this]{ attach(false); input->setFocus(); });
    iconButton(folder,"folder","选择文件");
    folder->setFixedSize(34,34);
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
