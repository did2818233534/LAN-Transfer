#pragma once
#include <QPainter>
#include <QPainterPath>
#include <QFileInfo>

class FileIcon final : public QWidget {
    QString name;
  public:
    explicit FileIcon(QString filename) : name(std::move(filename)) { setFixedSize(40, 50); }
  protected:
    void paintEvent(QPaintEvent *) override {
        QString ext = QFileInfo(name).suffix().toUpper();
        QString mark = ext.isEmpty() ? "FILE" : ext.left(4);
        QColor color("#517699");
        bool archive = QStringList{"7Z","ZIP","RAR","TAR","GZ","XZ","BZ2"}.contains(ext);
        if (archive) color = "#356df5";
        else if (QStringList{"DOC","DOCX","DOCM","DOT","DOTX","RTF","ODT"}.contains(ext)) {
            mark = "W"; color = "#2466cf";
        } else if (QStringList{"XLS","XLSX","XLSM","CSV","ODS"}.contains(ext)) {
            mark = "X"; color = "#148456";
        } else if (QStringList{"PPT","PPTX","PPTM","ODP"}.contains(ext)) {
            mark = "P"; color = "#cf552e";
        } else if (ext == "PDF") color = "#db4144";
        bool audio = QStringList{"MP3","WAV","FLAC","AAC","OGG","M4A","OPUS","WMA","AMR","MID"}.contains(ext);
        bool video = QStringList{"MP4","MOV","AVI","MKV","WEBM","M4V","3GP","MPEG","WMV","FLV","TS"}.contains(ext);
        bool image = QStringList{"JPG","JPEG","PNG","GIF","SVG","WEBP","BMP","HEIC","AVIF","TIFF","ICO"}.contains(ext);
        if (audio) color = "#8553ce";
        if (video) color = "#bf467b";
        if (image) color = "#16867e";
        QPainter p(this);
        p.scale(width()/40., height()/50.);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath page;
        page.moveTo(5,0); page.lineTo(26,0); page.lineTo(40,14); page.lineTo(40,45);
        page.quadTo(40,50,35,50); page.lineTo(5,50); page.quadTo(0,50,0,45);
        page.lineTo(0,5); page.quadTo(0,0,5,0);
        p.fillPath(page,color);
        QPainterPath fold;
        fold.moveTo(26,0); fold.lineTo(40,14); fold.lineTo(30,14); fold.quadTo(26,14,26,10);
        p.fillPath(fold,color.darker(135));
        p.setBrush(Qt::white);
        p.setPen(Qt::NoPen);
        if (video) {
            p.drawPolygon(QPolygonF{{15,20},{29,29},{15,38}});
        } else if (audio) {
            p.drawEllipse(QRectF(12,30,10,8));
            p.fillRect(19,19,3,15,Qt::white);
            p.drawPolygon(QPolygonF{{21,19},{29,22},{29,26},{21,23}});
        } else if (image) {
            p.drawEllipse(QRectF(22,19,6,6));
            p.drawPolygon(QPolygonF{{7,37},{16,24},{23,32},{27,28},{34,37}});
        } else if (archive) {
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(11,19,18,21),2,2);
            for (int i=0;i<5;i++) p.fillRect(17+(i%2)*3,21+i*2,3,2,color);
            p.setPen(QPen(color,1.6)); p.setBrush(Qt::NoBrush); p.drawRect(QRectF(18,32,4,5));
        } else {
            p.setPen(Qt::white);
            QFont font = p.font();
            font.setBold(true);
            font.setPixelSize(mark.size()==1 ? 23 : mark.size()>3 ? 10 : 13);
            p.setFont(font);
            p.drawText(QRect(0,14,40,31), Qt::AlignCenter, mark);
        }
    }
};

#include <QAbstractButton>
class DownloadButton final : public QAbstractButton {
  public:
    DownloadButton(QWidget *parent, int diameter) : QAbstractButton(parent) {
        setFixedSize(diameter, diameter);
        setCursor(Qt::PointingHandCursor);
        setToolTip("下载");
        setAttribute(Qt::WA_Hover);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(width()/32.,height()/32.);
        p.setBrush(QColor(15,24,35,isDown() ? 225 : underMouse() ? 195 : 145));
        p.setPen(QPen(QColor(255,255,255,210),1.25));
        p.drawEllipse(QRectF(1,1,30,30));
        p.setPen(QPen(Qt::white,2.1,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        QPainterPath arrow;
        arrow.moveTo(16,8); arrow.lineTo(16,23);
        arrow.moveTo(10,17); arrow.lineTo(16,23); arrow.lineTo(22,17);
        p.drawPath(arrow);
    }
};
