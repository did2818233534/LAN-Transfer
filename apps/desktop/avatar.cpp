#include "panel.hpp"
#include "controls.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QXmlStreamReader>

static QImage preset(QString n, int size) {
    QFile file(":/controls/ic_avatar" + n + ".xml");
    if (!file.open(QIODevice::ReadOnly)) return {};
    QXmlStreamReader xml(&file);
    QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' width='96' height='96' viewBox='0 0 96 96'>";
    while (!xml.atEnd()) {
        if (xml.readNext()!=QXmlStreamReader::StartElement || xml.name()!=u"path") continue;
        auto attrs=xml.attributes();
        svg += QString("<path fill='%1' d='%2'/>").arg(attrs.value("android:fillColor").toString(),
            attrs.value("android:pathData").toString()).toUtf8();
    }
    svg += "</svg>";
    QBuffer buffer(&svg);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer,"svg");
    reader.setScaledSize({size,size});
    return reader.read();
}

QPixmap Window::portrait(Text key, int side) {
    int size=qRound(side*devicePixelRatioF());
    auto cacheKey="avatar/"+QString::number(size)+"/"+key;
    QPixmap result;
    if (QPixmapCache::find(cacheKey,&result)) return result;
    QImage image;
    if (key.startsWith("/9j/")) {
        QByteArray data=QByteArray::fromBase64(key.toLatin1());
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer,"JPEG");
        if (reader.size()==QSize(128,128)) image=reader.read();
    }
    if (image.isNull()) image=preset(key.size()==1 ? key : "0",size);
    result=QPixmap(size,size);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(0,0,size,size,size*.15,size*.15);
    painter.setClipPath(clip);
    painter.drawImage(result.rect(),image);
    painter.end();
    result.setDevicePixelRatio(devicePixelRatioF());
    QPixmapCache::insert(cacheKey,result);
    return result;
}

void Window::chooseAvatar() {
    Panel dialog(this,"我的头像",qBound(340,px(360),428));
    auto layout=dialog.body;
    auto top=new QHBoxLayout;
    layout->addLayout(top);
    auto preview=new QLabel;
    top->addWidget(preview);
    top->addStretch();
    auto grid=new QGridLayout;
    grid->setSpacing(8);
    QList<QPushButton *> presets;
    auto value=state["avatar"].toString();
    auto show=[&] {
        preview->setPixmap(portrait(value,72));
        for(int i=0;i<presets.size();++i)
            presets[i]->setChecked(value==Text::number(i));
    };
    dialog.rule();
    layout->addLayout(grid);
    for (int i=0;i<6;i++) {
        auto item=new QPushButton;
        auto key=Text::number(i);
        item->setIcon(QIcon(portrait(key,60)));
        item->setIconSize({60,60});
        item->setObjectName("tile");
        item->setFixedSize(74,74);
        item->setCheckable(true);
        presets<<item;
        item->setAccessibleName(Text("内置头像 %1").arg(i+1));
        grid->addWidget(item,i/3,i%3,Qt::AlignCenter);
        connect(item,&QPushButton::clicked,&dialog,[&,key]{ value=key; show(); });
    }
    show();
    auto upload=button(top,"选择图片",[&] {
        auto file=QFileDialog::getOpenFileName(&dialog,"选择头像",{},"图片 (*.jpg *.jpeg *.png *.webp *.bmp)");
        if (file.isEmpty()) return;
        QImageReader reader(file);
        reader.setAutoTransform(true);
        reader.setScaledSize(reader.size().scaled(1024,1024,Qt::KeepAspectRatio));
        auto image=reader.read();
        int side=qMin(image.width(),image.height());
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        if (side<=0 || !image.copy((image.width()-side)/2,(image.height()-side)/2,side,side)
                .scaled(128,128,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).save(&buffer,"JPEG",85)) {
            QMessageBox::warning(&dialog,"头像","无法读取图片");
            return;
        }
        value=Text::fromLatin1(buffer.data().toBase64());
        show();
    });
    upload->setIcon(glyph("photo"));
    upload->setIconSize({18,18});
    dialog.rule();
    auto actions=new QHBoxLayout;
    layout->addLayout(actions);
    actions->addStretch();
    button(actions,"取消",[&]{ dialog.reject(); });
    button(actions,"保存",[&]{ dialog.accept(); })->setObjectName("primary");
    for(auto b:dialog.findChildren<QPushButton *>()) {
        b->setAutoDefault(false);
        b->setCursor(Qt::PointingHandCursor);
    }
    if (dialog.exec()==QDialog::Accepted) submit({{"op","avatar"},{"value",value}});
}
