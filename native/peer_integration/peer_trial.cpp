#include <QCoreApplication>
#include <QFile>
#include <QTemporaryFile>
#include <QTimer>
#include "peer_sync.h"
#include <iostream>

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv); PeerSync peer;
    QString validation;
    if (peer.connectTo("bad id",&validation,QUrl("ws://127.0.0.1:3967/")) || validation.isEmpty()) return 1;
    if (peer.connectTo("testhost",&validation,QUrl("ws://example.org/"))) return 1;
    QTemporaryFile source; if (!source.open() || source.write(QByteArray(65536,'z'))!=65536 || !source.flush()) return 1;
    const QString sourcePath=source.fileName(); source.close();
    bool page=false,file=false; int result=1;
    auto done=[&] { if (page && file) { result=0; std::cout<<"native-received-page-and-file"<<std::endl; app.quit(); } };
    QObject::connect(&peer,&PeerSync::statusChanged,&app,[](const QString &status) { std::cerr<<status.toStdString()<<std::endl; });
    QObject::connect(&peer,&PeerSync::connectedChanged,&app,[&](bool connected) {
        if (connected && !peer.sendPage(3,12)) std::cerr<<"page send failed"<<std::endl;
    });
    QObject::connect(&peer,&PeerSync::pageReceived,&app,[&](int index,int total) { page=index==4 && total==12; done(); });
    QObject::connect(&peer,&PeerSync::fileReceived,&app,[&](const QString &path,const QString &name,const QString &mime) {
        QFile received(path); file=received.open(QIODevice::ReadOnly) && name=="browser.pdf" && mime=="application/pdf" && received.readAll()==QByteArray(65536,'a');
        QString error; if (file && !peer.sendFile(sourcePath,"native.pdf","application/pdf",&error)) std::cerr<<error.toStdString()<<std::endl;
        done();
    });
    QString error;
    if (!peer.connectTo("testhost",&error,QUrl("ws://127.0.0.1:3967/"))) { std::cerr<<error.toStdString()<<std::endl; return 1; }
    QTimer::singleShot(20000,&app,&QCoreApplication::quit); app.exec(); peer.disconnectPeer(); return result;
}
