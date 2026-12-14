#include "panel.hpp"
#include <QButtonGroup>

void Window::preferences() {
    enum { Avatar=2, PairCode, Manual, DeviceName };
    for (;;) {
        int result;
        {
            Panel panel(this,"设置",qBound(394,px(408),480));
            auto body=panel.body;
            auto row=[&](Text name) {
                auto h=new QHBoxLayout;
                h->setSpacing(6);
                body->addLayout(h);
                auto label=new QLabel(name);
                h->addWidget(label,1);
                return h;
            };
            auto action=[&](QBoxLayout *layout,Text name,int code) {
                auto b=button(layout,name,[&panel,code]{ panel.done(code); });
                b->setObjectName("quiet");
                return b;
            };
            auto profile=row("我的头像");
            auto photo=action(profile,"更换",Avatar);
            avatarButton=photo;
            photo->setIcon(QIcon(portrait(state["avatar"].toString(),36)));
            photo->setIconSize({36,36});
            nameButton=action(row("设备名称"),"",DeviceName);
            refreshName();
            auto pair=row("设备连接");
            if (!state["active"].toBool()) action(pair,"手动连接",Manual);
            action(pair,"更换配对码",PairCode);
            panel.rule();
            auto segments=[&](Text title,QStringList names,int current,auto apply) {
                auto h=row(title);
                auto group=new QButtonGroup(&panel);
                auto rail=new QFrame;
                rail->setObjectName("rail");
                h->addWidget(rail);
                auto choices=new QHBoxLayout(rail);
                choices->setContentsMargins(3,3,3,3);
                choices->setSpacing(2);
                for (int i=0;i<names.size();++i) {
                    auto b=button(choices,names[i],[apply,i]{apply(i);});
                    b->setObjectName("choice");
                    group->addButton(b);
                    b->setCheckable(true);
                    b->setChecked(current==i);
                }
            };
            QStringList modes={"auto","light","dark"};
            segments("外观",{"跟随系统","浅色","深色"},modes.indexOf(settings.value("appearance","auto").toString()),
                [this,modes](int i){
                    settings.setValue("appearance",modes[i]);
                    qApp->setProperty("appearance",modes[i]);
                    theme();
                    if (!state.isEmpty()) render(state);
                });
            auto scale=row("界面缩放");
            auto minus=button(scale,"−",[this]{setZoom(zoom-10);});
            auto reset=button(scale,"",[this]{setZoom(100);});
            reset->setToolTip("还原为 100%（Ctrl+0）");
            auto plus=button(scale,"+",[this]{setZoom(zoom+10);});
            minus->setAccessibleName("缩小");
            plus->setAccessibleName("放大");
            auto refresh=[=,this]{
                reset->setText(Text::number(zoom)+"%");
                minus->setEnabled(zoom>80);
                plus->setEnabled(zoom<150);
            };
            refresh();
            for (auto b:{minus,reset,plus}) connect(b,&QPushButton::clicked,&panel,refresh);
            panel.rule();
            addAutostart(row("开机自启"));
            segments("关闭窗口时",{"收进托盘","直接退出"},settings.value("closeToTray",true).toBool()?0:1,
                [this](int i){settings.setValue("closeToTray",i==0);settings.sync();});
            for(auto b:panel.findChildren<QPushButton *>()) {
                b->setAutoDefault(false);
                b->setCursor(Qt::PointingHandCursor);
            }
            result=panel.exec();
        }
        if (result==Avatar) chooseAvatar();
        else if (result==DeviceName) editDeviceName();
        else if (result==PairCode) editCode();
        else if (result==Manual) {
            QStringList hosts;
            for (auto a:QNetworkInterface::allAddresses())
                if (a.protocol()==QAbstractSocket::IPv4Protocol && !a.isLoopback()) hosts<<a.toString();
            Panel manual(this,"手动连接",420);
            auto addresses=new QLabel("本机 "+hosts.join("  "));
            addresses->setWordWrap(true);
            manual.body->addWidget(addresses);
            auto address=new QLineEdit;
            address->setPlaceholderText("对端 IP");
            manual.body->addWidget(address);
            auto connectButton=button(manual.body,"连接",[&]{manual.accept();});
            connectButton->setObjectName("primary");
            connectButton->setDefault(true);
            connectButton->setEnabled(false);
            connect(address,&QLineEdit::textChanged,&manual,[=](Text text){
                connectButton->setEnabled(QHostAddress(text.trimmed()).protocol()==QAbstractSocket::IPv4Protocol);
            });
            address->setFocus();
            if (manual.exec()==QDialog::Accepted) {
                auto ip=address->text().trimmed();
                pair(ip);
                return;
            }
        } else break;
    }
}
