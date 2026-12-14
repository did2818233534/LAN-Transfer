#include "panel.hpp"
#ifdef _WIN32
#include <windows.h>
#include <wincred.h>
#endif

namespace {
// Each local profile has its own entry. Never pass the secret in argv or desktop.ini.
bool credential(const QString &profile, QByteArray &code, bool write) {
#ifdef _WIN32
    auto target = ("LANTransfer/" + profile).toStdWString();
    if (write) {
        CREDENTIALW item{};
        item.Type = CRED_TYPE_GENERIC;
        item.TargetName = target.data();
        item.Persist = CRED_PERSIST_LOCAL_MACHINE;
        item.CredentialBlob = reinterpret_cast<LPBYTE>(code.data());
        item.CredentialBlobSize = DWORD(code.size());
        return CredWriteW(&item, 0);
    }
    PCREDENTIALW item = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &item))
        return false;
    code = QByteArray(reinterpret_cast<char *>(item->CredentialBlob), item->CredentialBlobSize);
    CredFree(item);
#else
    QProcess tool;
    QStringList args = write ? QStringList{"store", "--label=互传配对码"} : QStringList{"lookup"};
    args << "application" << "dev.near.chat" << "profile" << profile;
    tool.start("/usr/bin/secret-tool", args);
    if (!tool.waitForStarted(2000))
        return false;
    if (write)
        tool.write(code);
    tool.closeWriteChannel();
    if (!tool.waitForFinished(10000) || tool.exitStatus() != QProcess::NormalExit || tool.exitCode())
        return false;
    if (!write)
        code = tool.readAllStandardOutput();
#endif
    return code.size() >= 8 && code.size() <= 128;
}
}

void Window::pair(Text ip, bool quiet) {
    QByteArray code;
    auto profile = settings.value("profile").toString();
    if (!profile.isEmpty() && credential(profile, code, false)) {
        startPair(QString::fromUtf8(code), ip);
        return;
    }
    if (quiet) promptOnRestore=true;
    else editCode(ip, !profile.isEmpty());
}

void Window::startPair(Text code, Text ip) {
    info->setText("正在配对…");
    submit({{"op", "pair"}, {"ip", ip}, {"password", code}});
}

void Window::editCode(Text ip, bool unavailable) {
    auto profile = settings.value("profile").toString();
    Panel d(this,profile.isEmpty() ? "设置配对码" : "更换配对码",440);
    auto box=d.body;
    if (unavailable)
        box->addWidget(new QLabel("无法读取已保存的配对码，请检查系统密钥库"));
    if (state["active"].toBool())
        box->addWidget(new QLabel("更换后将断开当前连接"));
    if (int n = state["pending"].toInt(); n > 0)
        box->addWidget(new QLabel(Text("首台连接设备会收到 %1 条离线消息").arg(n)));
    auto input = new QLineEdit;
    input->setEchoMode(QLineEdit::Password);
    input->setPlaceholderText("各设备输入相同配对码（8–128 字节）");
    box->addWidget(input);
    input->setFocus();
    auto error = new QLabel;
    error->setStyleSheet(themed("color:#ad382e;font-size:13px"));
    error->hide();
    box->addWidget(error);
    connect(input, &QLineEdit::textEdited, error, &QWidget::hide);
    auto save = button(box, "保存并配对", [&] {
        auto code = input->text().toUtf8();
        if (input->text().trimmed().isEmpty() || code.size() < 8 || code.size() > 128) {
            error->setText("请输入 8–128 字节的配对码");
        } else {
            if (profile.isEmpty())
                profile = QUuid::createUuid().toString(QUuid::WithoutBraces);
            if (credential(profile, code, true)) {
                settings.setValue("profile", profile);
                settings.sync();
                d.accept();
                return;
            }
            error->setText("无法保存配对码，请解锁系统密钥库");
        }
        error->show();
        input->setFocus();
    });
    save->setObjectName("primary");
    save->setDefault(true);
    button(box, "仅本次配对", [&] {
        auto n = input->text().toUtf8().size();
        if (!input->text().trimmed().isEmpty() && n >= 8 && n <= 128)
            d.accept();
        else {
            error->setText("请输入 8–128 字节的配对码");
            error->show();
        }
    });
    if (d.exec() == QDialog::Accepted)
        startPair(input->text(), ip);
}
