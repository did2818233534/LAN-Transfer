#include "panel.hpp"

void Window::refreshName() {
    auto name=state["deviceName"].toString();
    if (name.isEmpty()) name="设备 "+state["me"].toString().left(6);
    nameButton->ensurePolished();
    auto shortName=nameButton->fontMetrics().elidedText(name,Qt::ElideRight,205);
    nameButton->setText(shortName.replace("&","&&")+"   ›");
    nameButton->setToolTip(Qt::convertFromPlainText(name));
}

void Window::editDeviceName() {
    Panel dialog(this,"设备名称",404);
    auto input=new QLineEdit(state["deviceName"].toString());
    input->setPlaceholderText("输入设备名称");
    input->selectAll();
    dialog.body->addWidget(input);
    auto hint=new QLabel("最多 32 个字符，留空恢复默认名称");
    hint->setStyleSheet(themed("color:#607482;"));
    dialog.body->addWidget(hint);
    auto actions=new QHBoxLayout;
    dialog.body->addLayout(actions);
    actions->addStretch();
    button(actions,"取消",[&]{dialog.reject();});
    auto save=button(actions,"保存",[&]{
        const auto value=input->text().trimmed();
        if (value.toUcs4().size()>32 || value.contains(QRegularExpression("[\\p{Cc}]"))) {
            hint->setText("请输入不超过 32 个字符的单行名称");
            hint->setStyleSheet(themed("color:#ad382e;"));
            input->setFocus();
            return;
        }
        submit({{"op","deviceName"},{"value",value}});
        dialog.accept();
    });
    save->setObjectName("primary");
    save->setDefault(true);
    input->setFocus();
    dialog.exec();
}
