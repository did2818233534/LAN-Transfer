#include <QApplication>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QBoxLayout>
#include <QImageReader>
#include <QtCore>
#include <QtNetwork>
using J=QJsonObject;
using S=QString;
using B=QByteArray;
S uid(){return QUuid::createUuid().toString(QUuid::Id128);}
B json(J v){return QJsonDocument(v).toJson(QJsonDocument::Compact);}
B sha(B v){return QCryptographicHash::hash(v,QCryptographicHash::Sha256).toHex();}
bool valid(S s){return QRegularExpression("^[a-f0-9]{32}$").match(s).hasMatch()&&s.size()==32;}
bool lan(QHostAddress a){
return a.isLoopback()||a.isInSubnet(QHostAddress("10.0.0.0"),8)||a.isInSubnet(QHostAddress("172.16.0.0"),12)||a.isInSubnet(QHostAddress("192.168.0.0"),16);
}
struct Server:QTcpServer{
 std::function<void(qintptr)> accept;
 void incomingConnection(qintptr fd)override{accept(fd);}
};
struct Chat:QWidget{
 Server server;
 QSslSocket *sock=nullptr;
 QListWidget *list=new QListWidget;
 QLabel *status=new QLabel("离线 · 消息将在下次连接时投递");
 QLineEdit *ip=new QLineEdit,*pw=new QLineEdit,*input=new QLineEdit;
 QList<J> rows;
 S me,peer,challenge,client,remote;
 B cert,key,buffer;
 bool host=false;
 QMap<S,QFile*> sending,receiving;
 QTimer pump;
 int port=43721;
 S path(S id){return "download/"+id;}
 J *find(S id){for(auto &m:rows)if(m["id"]==id)return &m;return nullptr;}
 bool save(){
 QSaveFile f("messages.json"); QJsonArray a;for(auto m:rows)a.append(m);
 B b=QJsonDocument(a).toJson(QJsonDocument::Compact);
 if(f.open(QFile::WriteOnly)&&f.write(b)==b.size()&&f.commit())return true;
 status->setText("记录保存失败，请检查磁盘");return false;
 }
 void showRows(){
 QSet<S> selected;for(auto it:list->selectedItems())selected.insert(it->data(256).toString());
 list->clear();
 for(auto m:rows){
 S id=m["id"].toString(),n=m["name"].toString(),t=m["text"].toString();
 bool own=m["mine"].toBool();
 auto it=new QListWidgetItem(list);it->setData(256,id);
 if(!n.isEmpty()){
 S ext=QFileInfo(n).suffix().toUpper();
 if(ext=="DOC"||ext=="DOCX")ext="Word";
 t="【"+ext+"】 "+n+"   "+QLocale().formattedDataSize(m["size"].toInteger());
 QPixmap p;if(p.loadFromData(B::fromBase64(m["thumb"].toString().toLatin1()),"JPEG"))it->setIcon(p);
 if(!own)t+=QFile::exists(path(id))?"   已接收":receiving.contains(id)?"   接收中…":"   双击接收";
 }
 it->setText(t+"\n"+(own?(m["ack"].toBool()?"我 · 已送达":"我 · 待投递"):"对方 · "+m["peer"].toString().left(6)));
 it->setTextAlignment(own?Qt::AlignRight:Qt::AlignLeft);
 it->setBackground(QColor(own?"#c6f5dd":"#ffffff"));it->setSelected(selected.contains(id));
 }
 list->scrollToBottom();
 }
 void frame(B b){
 if(!sock)return;
 quint32 len=qToBigEndian(quint32(b.size()));sock->write((char*)&len,4);sock->write(b);
 }
 void send(J j){frame(json(j));}
 void offer(J &m){
 if(peer.isEmpty()||!m["mine"].toBool()||m["ack"].toBool())return;
 if(!m["peer"].toString().isEmpty()&&m["peer"]!=peer)return;
 m["peer"]=peer;if(!save())return;
 J out=m;for(auto k:{"peer","mine","ack","source","mtime"})out.remove(k);send(out);
 }
 void add(S text,S file={},S name={}){
 S id=uid();J m{{"op","msg"},{"id",id},{"mine",true},{"text",text}};
 if(!file.isEmpty()){
 QFileInfo fi(file);S dst=path(id);
 if(!fi.isFile()){status->setText("源文件不可用");return;}
 if(fi.size()<=104857600){
 if(!QFile::copy(file,dst)){status->setText("复制失败");return;}
 }else{
 S src=fi.canonicalFilePath();
#ifdef Q_OS_WIN
 m["source"]=src;dst=src;
#else
 if(!QFile::link(src,dst)){status->setText("创建软链接失败");return;}
#endif
 }
 m["size"]=fi.size();m["name"]=name.isEmpty()?fi.fileName():name;
 m["mtime"]=QFileInfo(dst).lastModified().toMSecsSinceEpoch();
 QImageReader r(dst);r.setDecideFormatFromContent(true);
 if(r.size().isValid()){r.setScaledSize(r.size().scaled(240,240,Qt::KeepAspectRatio));r.setAutoTransform(true);QBuffer buf;buf.open(QIODevice::WriteOnly);
 if(r.read().save(&buf,"JPEG",75))m["thumb"]=S::fromLatin1(buf.data().toBase64());}
 }
 rows.append(m);if(save())offer(rows.last());showRows();
 }
 void stop(S why){
 server.close();if(sock){sock->disconnect(this);sock->abort();sock->deleteLater();sock=nullptr;}
 peer.clear();buffer.clear();key.clear();qDeleteAll(sending);sending.clear();
 for(auto f:receiving){f->remove();delete f;}receiving.clear();status->setText(why);showRows();
 }
 B proof(B role){
 return QMessageAuthenticationCode::hash(role+":"+remote.toLatin1()+":"+client.toLatin1()+":"+cert,key,QCryptographicHash::Sha256).toHex();
 }
 void derive(){key=QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,pw->text().toUtf8(),challenge.toLatin1(),210000,32);}
 void process(B b){
 if(b.startsWith('#')&&!peer.isEmpty()){
 S id=S::fromLatin1(b.mid(1,32));auto f=receiving.value(id);auto m=find(id);
 if(!f||!m||b.size()<=33||f->size()+b.size()-33>(*m)["size"].toInteger()||f->write(b.constData()+33,b.size()-33)!=b.size()-33)stop("文件写入失败");
 return;
 }
 J j=QJsonDocument::fromJson(b).object();S op=j["op"].toString(),id=j["id"].toString();
 if(peer.isEmpty()){
 if(!valid(id)||id==me)return stop("设备标识异常");
 if(!host&&op=="hello"&&challenge.isEmpty()){
 challenge=j["nonce"].toString();if(!valid(challenge))return stop("握手失败");
 remote=id;client=me;derive();send({{"op","auth"},{"id",me},{"proof",S::fromLatin1(proof("C"))}});return;
 }
 if(host){client=id;remote=me;}
 if((host?op!="auth":op!="ok"||remote!=id)||key.isEmpty()||j["proof"].toString().toLatin1()!=proof(host?"C":"S"))return stop("配对失败，请检查密码");
 if(host)send({{"op","ok"},{"id",me},{"proof",S::fromLatin1(proof("S"))}});
 peer=id;status->setText("已加密连接  ·  "+peer.left(6));for(auto &m:rows)offer(m);return;
 }
 if(!valid(id))return stop("消息格式错误");
 J *m=find(id);
 if(op=="msg"){
 if(!m){
 S n=j["name"].toString();auto size=j["size"].toInteger();
 if(size<0||n.size()>512||j["thumb"].toString().size()>150000||j["text"].toString().size()>65536)return stop("消息过大");
 rows.append(J{{"id",id},{"name",n},{"size",size},{"text",j["text"].toString()},{"thumb",j["thumb"].toString()},{"peer",peer}});
 showRows();
 }else if((*m)["mine"].toBool()||(*m)["peer"]!=peer)return;
 if(save())send({{"op","ack"},{"id",id}});return;
 }
 if(!m||(*m)["peer"]!=peer)return;
 bool mine=(*m)["mine"].toBool();
 if(op=="ack"&&mine){(*m)["ack"]=true;save();showRows();}
 if(op=="get"&&mine&&!(*m)["name"].toString().isEmpty()&&!sending.contains(id)){
 auto f=new QFile((*m)["source"].toString(path(id)));
 if(!f->open(QFile::ReadOnly)||f->size()!=(*m)["size"].toInteger()||QFileInfo(*f).lastModified().toMSecsSinceEpoch()!=(*m)["mtime"].toInteger()){
 delete f;send({{"op","fail"},{"id",id}});}else sending[id]=f;
 }
 if((op=="done"||op=="fail")&&receiving.contains(id)){
 auto f=receiving.take(id);
 if(op!="done"||f->size()!=(*m)["size"].toInteger()||!f->flush()||!f->rename(path(id))){f->remove();status->setText("接收失败，源文件可能已变更");}
 delete f;showRows();
 }
 }
 void attach(qintptr fd=-1){
 auto s=sock=new QSslSocket(this);challenge.clear();
 connect(s,&QSslSocket::encrypted,this,[this,s]{
 cert=sha((host?s->localCertificate():s->peerCertificate()).toDer());
 if(host){challenge=uid();remote=me;derive();send({{"op","hello"},{"id",me},{"nonce",challenge}});}
 });
 connect(s,&QSslSocket::readyRead,this,[this,s]{
 buffer+=s->readAll();while(buffer.size()>=4){
 int n=qFromBigEndian<quint32>(buffer.constData());if(n<=0||n>1048576)return stop("无效数据");
 if(buffer.size()<n+4)return;B b=buffer.mid(4,n);buffer.remove(0,n+4);process(b);}
 });
 connect(s,&QSslSocket::errorOccurred,this,[this,s]{stop("连接中断 · "+s->errorString());});
 QTimer::singleShot(15000,s,[this,s]{if(sock==s&&peer.isEmpty())stop("配对超时");});
 s->setProtocol(QSsl::TlsV1_3);s->setPeerVerifyMode(QSslSocket::VerifyNone);
 if(host){
 s->setSocketDescriptor(fd);if(!lan(s->peerAddress()))return stop("仅限局域网");
 s->setLocalCertificate("cert.pem");s->setPrivateKey("key.pem",QSsl::Ec);s->startServerEncryption();
 }else s->connectToHostEncrypted(ip->text(),port);
 }
 void pair(){
 stop("正在连接…");if(pw->text().size()<10)return stop("请使用至少 10 位随机密码");
 host=ip->text().isEmpty();
 if(!host){if(!lan(QHostAddress(ip->text())))return stop("请输入私网 IPv4 地址");return attach();}
 if(!QFile::exists("cert.pem")&&QProcess::execute("openssl",{"req","-x509","-newkey","ec","-pkeyopt","ec_paramgen_curve:prime256v1","-nodes","-days","3650","-subj","/CN=Near","-keyout","key.pem","-out","cert.pem"})!=0)return stop("请安装 OpenSSL 命令行工具");
 if(!server.listen(QHostAddress::AnyIPv4,port))return stop(server.errorString());
 status->setText("等待另一端输入本机 IP 和相同密码");
 }
 void action(int a){
 QStringList ids;for(auto it:list->selectedItems())ids<<it->data(256).toString();
 S dir;if(a==2){dir=QFileDialog::getExistingDirectory(this);if(dir.isEmpty())return;}
 for(auto id:ids){
 auto ptr=find(id);if(!ptr)continue;J m=*ptr;S n=m["name"].toString(),src=m["source"].toString(path(id)),t=m["text"].toString();
 if(a==0){
 if(!n.isEmpty()&&!m["mine"].toBool()&&!QFile::exists(path(id))&&!receiving.contains(id)){
 if(peer.isEmpty()||m["peer"]!=peer){status->setText("请连接原发送设备");continue;}
 auto f=new QFile(path(id)+".part");if(!f->open(QFile::WriteOnly)){delete f;continue;}receiving[id]=f;send({{"op","get"},{"id",id}});}
 }else if(a==1)add(t,n.isEmpty()?S():src,n);
 else if(a==2){
 S dest=dir+"/"+id.left(8)+"-"+(n.isEmpty()?"消息.txt":QFileInfo(n.replace('\\','/')).fileName());
 if(n.isEmpty()){QFile f(dest);if(f.open(QFile::NewOnly|QFile::WriteOnly))f.write(t.toUtf8());}
 else if(!QFile::copy(src,dest))status->setText("导出失败，请先接收或检查重名");
 }else if(!receiving.contains(id)&&!sending.contains(id)){QFile::remove(path(id));rows.removeAll(m);}
 }
 save();showRows();
 }
 Chat(){
 S root=qEnvironmentVariable("NEAR_HOME",QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
 QDir().mkpath(root+"/download");QDir::setCurrent(root);QFile::setPermissions(root,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
 QFile f("device");if(f.open(QFile::ReadOnly))me=f.readAll();else{me=uid();if(!f.open(QFile::WriteOnly))qFatal("storage");f.write(me.toLatin1());}f.close();
 QFile db("messages.json");if(db.open(QFile::ReadOnly))for(auto v:QJsonDocument::fromJson(db.readAll()).array())rows<<v.toObject();
 server.accept=[this](qintptr fd){server.close();attach(fd);};
 connect(&pump,&QTimer::timeout,this,[this]{
 while(sock&&!sending.isEmpty()&&sock->bytesToWrite()<524288){
 S id=sending.firstKey();auto f=sending[id];B b=f->read(262144);
 if(b.isEmpty()){send({{"op","done"},{"id",id}});delete sending.take(id);}else frame("#"+id.toLatin1()+b);
 }});pump.start(4);
 setWindowTitle("近传 · Near");resize(650,760);
 setStyleSheet("QWidget{background:#f1f5f6;color:#17383b;font-size:15px}QPushButton{background:#126860;color:white;border-radius:8px;padding:9px}QPushButton:hover{background:#18867a}QLineEdit{background:white;border:1px solid #d7e1df;border-radius:8px;padding:9px}QListWidget{border:none}QListWidget::item{padding:12px;border-radius:10px}QListWidget::item:selected{background:#88ced5;color:#123}");
 auto box=new QVBoxLayout(this);box->setContentsMargins(18,18,18,18);
 auto bar=[&]{auto h=new QHBoxLayout;box->addLayout(h);return h;};
 auto btn=[&](QHBoxLayout*h,S t,auto fn){auto b=new QPushButton(t);h->addWidget(b);connect(b,&QPushButton::clicked,this,fn);};
 S title="近传   /   本机 "+me.left(6);for(auto a:QNetworkInterface::allAddresses())if(lan(a)&&!a.isLoopback())title+="    "+a.toString();
 box->addWidget(new QLabel(title));auto h=bar();
 ip->setPlaceholderText("对端 IP · 留空等待");pw->setPlaceholderText("配对密码");pw->setEchoMode(QLineEdit::Password);h->addWidget(ip);h->addWidget(pw);
 btn(h,"配对",[this]{pair();});btn(h,"断开",[this]{stop("已断开");});box->addWidget(status);
 list->setSelectionMode(QAbstractItemView::ExtendedSelection);list->setWordWrap(true);list->setSpacing(5);list->setIconSize({116,116});box->addWidget(list);
 connect(list,&QListWidget::itemDoubleClicked,this,[this]{action(0);});
 h=bar();int i=0;for(S s:{"接收","发回","另存为","删除"}){btn(h,s,[this,i]{action(i);});i++;}
 h=bar();btn(h,"＋ 文件",[this]{for(auto file:QFileDialog::getOpenFileNames(this))add("",file);});
 input->setPlaceholderText("输入消息，回车发送");h->addWidget(input);
 auto post=[this]{if(!input->text().isEmpty()){add(input->text());input->clear();}};
 btn(h,"发送",post);connect(input,&QLineEdit::returnPressed,this,post);showRows();
 }
};
#ifndef TEST
int main(int argc,char**argv){QApplication app(argc,argv);app.setApplicationName("Near");Chat w;w.show();return app.exec();}
#endif
