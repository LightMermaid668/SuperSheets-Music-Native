#include "peer_sync.h"
#include "peer_binarypack.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkProxyFactory>
#include <QNetworkProxyQuery>
#include <QRegularExpression>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QStandardPaths>
#include <QUrlQuery>
#include <QUuid>
#include <rtc/rtc.hpp>
#include <atomic>

namespace {
constexpr qint64 MaxFileBytes=128LL*1024*1024;
constexpr int FileChunkBytes=64*1024;
QString token() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QString safeName(const QString &input) {
    QString name=input; name.replace('\\','/'); name=name.section('/',-1).trimmed();
    name.remove(QRegularExpression(QStringLiteral("[\\x00-\\x1f<>:\"|?*]")));
    return name.left(150);
}
QString suffixFor(const QString &mime) {
    if (mime=="application/pdf") return ".pdf";
    if (mime=="image/png") return ".png";
    if (mime=="image/jpeg") return ".jpg";
    if (mime=="image/gif") return ".gif";
    return {};
}
}

struct PeerSync::Dispatch { QMutex mutex; PeerSync *owner=nullptr; };
struct PeerSync::Session {
    std::atomic_bool active{true};
    QString host, connection;
    std::shared_ptr<rtc::WebSocket> socket;
    std::shared_ptr<rtc::PeerConnection> peer;
    std::shared_ptr<rtc::DataChannel> channel;
    QMutex receiverMutex;
    PeerBinaryPack::Reassembler receiver;
    void signal(const QString &type,const QJsonObject &payload) {
        if (!active.load() || !socket || !socket->isOpen()) return;
        const auto json=QJsonDocument(QJsonObject{{"type",type},{"dst",host},{"payload",payload}}).toJson(QJsonDocument::Compact);
        try { socket->send(json.toStdString()); } catch (const std::exception &) {}
    }
};

void PeerSync::post(const std::weak_ptr<Dispatch> &weak, std::function<void(PeerSync &)> fn) {
    auto bridge=weak.lock(); if (!bridge) return;
    QMutexLocker lock(&bridge->mutex);
    if (!bridge->owner) return;
    QMetaObject::invokeMethod(bridge->owner,[bridge,fn=std::move(fn)] {
        PeerSync *target=nullptr;
        { QMutexLocker guard(&bridge->mutex); target=bridge->owner; }
        if (target) fn(*target);
    },Qt::QueuedConnection);
}

PeerSync::PeerSync(QObject *parent) : QObject(parent),dispatch(std::make_shared<Dispatch>()) {
    dispatch->owner=this;
    timeout.setSingleShot(true);
    connect(&timeout,&QTimer::timeout,this,[this] { fail(tr("接続がタイムアウトしました。")); });
    heartbeat.setInterval(5000);
    connect(&heartbeat,&QTimer::timeout,this,[this] {
        auto s=session; if (!s || !s->active || !s->socket->isOpen()) return;
        try { s->socket->send(std::string("{\"type\":\"HEARTBEAT\"}")); } catch (const std::exception &) { fail(tr("接続を維持できませんでした。")); }
    });
    sendTimer.setInterval(10); connect(&sendTimer,&QTimer::timeout,this,&PeerSync::sendNextChunk);
    transferTimeout.setSingleShot(true);
    connect(&transferTimeout,&QTimer::timeout,this,[this] { fail(tr("楽譜の転送がタイムアウトしました。")); });
}

PeerSync::~PeerSync() {
    blockSignals(true);
    { QMutexLocker lock(&dispatch->mutex); dispatch->owner=nullptr; }
    disconnectPeer();
}

bool PeerSync::connectTo(const QString &input, QString *error, const QUrl &signaling) {
    QString host=input.trimmed(); const QUrl maybeUrl(host);
    if (maybeUrl.isValid() && !maybeUrl.scheme().isEmpty()) host=QUrlQuery(maybeUrl).queryItemValue("host");
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_-]{0,127}$"));
    if (!valid.match(host).hasMatch()) { *error=tr("Web版に表示されているホストIDまたは接続URLを入力してください。"); return false; }
    const bool local=signaling.host()=="127.0.0.1" || signaling.host()=="localhost" || signaling.host()=="::1";
    if (signaling.scheme()!="wss" && !(local && signaling.scheme()=="ws")) { *error=tr("安全な接続先が必要です。"); return false; }
    disconnectPeer();
    auto s=std::make_shared<Session>(); s->host=host; s->connection="dc_"+token();
    const std::weak_ptr<Session> weak=s; const std::weak_ptr<Dispatch> bridge=dispatch;
    try {
        rtc::WebSocket::Configuration socketConfig; socketConfig.maxMessageSize=1024*1024;
        if (!local) {
            QUrl proxyTarget=signaling; proxyTarget.setScheme("https");
            for (const auto &proxy:QNetworkProxyFactory::systemProxyForQuery(QNetworkProxyQuery(proxyTarget))) {
                if (proxy.type()==QNetworkProxy::NoProxy) break;
                if (proxy.type()==QNetworkProxy::HttpProxy && !proxy.hostName().isEmpty() && proxy.port()>0 && proxy.user().isEmpty() && proxy.password().isEmpty()) {
                    socketConfig.proxyServer=rtc::ProxyServer(rtc::ProxyServer::Type::Http,proxy.hostName().toStdString(),proxy.port()); break;
                }
            }
        }
        QByteArray certificates; for (const auto &cert:QSslConfiguration::systemCaCertificates()) certificates+=cert.toPem();
        if (!certificates.isEmpty()) socketConfig.caCertificatePemFile=certificates.toStdString();
        s->socket=std::make_shared<rtc::WebSocket>(socketConfig);
        rtc::Configuration config; config.disableAutoNegotiation=true;
        if (!local) config.iceServers.emplace_back("stun:stun.l.google.com:19302");
        s->peer=std::make_shared<rtc::PeerConnection>(config);
        s->peer->onLocalDescription([weak](rtc::Description description) {
            auto current=weak.lock(); if (!current || !current->active) return;
            const QJsonObject sdp{{"type","offer"},{"sdp",QString::fromStdString(std::string(description))}};
            current->signal("OFFER",{{"type","data"},{"connectionId",current->connection},{"label",current->connection},{"serialization","binary"},{"reliable",true},{"sdp",sdp}});
        });
        s->peer->onLocalCandidate([weak](rtc::Candidate candidate) {
            auto current=weak.lock(); if (!current || !current->active) return;
            current->signal("CANDIDATE",{{"type","data"},{"connectionId",current->connection},{"candidate",QJsonObject{{"candidate",QString::fromStdString(candidate.candidate())},{"sdpMid",QString::fromStdString(candidate.mid())},{"sdpMLineIndex",0}}}});
        });
        s->peer->onStateChange([weak,bridge](rtc::PeerConnection::State state) {
            auto current=weak.lock(); if (!current || !current->active) return;
            if (state==rtc::PeerConnection::State::Failed || state==rtc::PeerConnection::State::Closed)
                post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("Web版との通信が切断されました。")); });
        });
        s->channel=s->peer->createDataChannel(s->connection.toStdString());
        s->channel->onOpen([weak,bridge] {
            post(bridge,[weak](PeerSync &owner) { auto current=weak.lock(); if (!current || owner.session!=current) return; owner.timeout.stop(); owner.online=true; emit owner.connectedChanged(true); emit owner.statusChanged(tr("Web版に接続しました。")); });
        });
        s->channel->onClosed([weak,bridge] {
            auto current=weak.lock(); if (!current || !current->active) return;
            post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("Web版との通信が切断されました。")); });
        });
        s->channel->onError([weak,bridge](rtc::string) {
            auto current=weak.lock(); if (!current || !current->active) return;
            post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("データ通信に失敗しました。")); });
        });
        s->channel->onMessage([weak,bridge](rtc::binary data) {
            auto current=weak.lock(); if (!current || !current->active) return;
            if (data.size()>size_t(PeerBinaryPack::MaxBytes)) { post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("受信データが大きすぎます。")); }); return; }
            const QByteArray packet(reinterpret_cast<const char*>(data.data()),qsizetype(data.size())); QVariantMap message; QString error;
            PeerBinaryPack::Reassembler::Result result;
            { QMutexLocker lock(&current->receiverMutex); result=current->receiver.receive(packet,&message,&error); }
            if (result==PeerBinaryPack::Reassembler::Result::Ready) post(bridge,[weak,message](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.handleMessage(message); });
            else if (result==PeerBinaryPack::Reassembler::Result::Error || result==PeerBinaryPack::Reassembler::Result::Closed)
                post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("受信データが不正か、接続が終了しました。")); });
        },[](rtc::string) {});
        s->socket->onMessage([](rtc::binary) {},[weak,bridge](rtc::string message) {
            auto current=weak.lock(); if (!current || !current->active || message.size()>1024*1024) return;
            QJsonParseError error; const auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(message),&error);
            if (error.error!=QJsonParseError::NoError || !doc.isObject()) return;
            const auto root=doc.object(); const auto type=root.value("type").toString(); const auto payload=root.value("payload").toObject();
            try {
                if (type=="OPEN") current->peer->setLocalDescription();
                else if ((type=="ANSWER" || type=="CANDIDATE") && root.value("src").toString()==current->host && payload.value("connectionId").toString()==current->connection) {
                    if (type=="ANSWER") { const auto sdp=payload.value("sdp").toObject(); current->peer->setRemoteDescription(rtc::Description(sdp.value("sdp").toString().toStdString(),"answer")); }
                    else { const auto candidate=payload.value("candidate").toObject(); current->peer->addRemoteCandidate(rtc::Candidate(candidate.value("candidate").toString().toStdString(),candidate.value("sdpMid").toString().toStdString())); }
                } else if (type=="ERROR" || type=="ID-TAKEN" || type=="INVALID-KEY" || type=="EXPIRE" || type=="LEAVE") {
                    post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("接続先を確認できませんでした。")); });
                }
            } catch (const std::exception &) { post(bridge,[weak](PeerSync &owner) { if (auto current=weak.lock(); current && owner.session==current) owner.fail(tr("接続情報を処理できませんでした。")); }); }
        });
        s->socket->onError([weak,bridge](rtc::string) { auto current=weak.lock(); if (current && current->active) post(bridge,[weak](PeerSync &owner) { if (auto alive=weak.lock(); alive && owner.session==alive) owner.fail(tr("接続サーバーに接続できませんでした。")); }); });
        s->socket->onClosed([weak,bridge] { auto current=weak.lock(); if (current && current->active) post(bridge,[weak](PeerSync &owner) { if (auto alive=weak.lock(); alive && owner.session==alive) owner.fail(tr("接続サーバーとの通信が切断されました。")); }); });
        QUrl url=signaling; url.setPath(url.path().endsWith('/')?url.path()+"peerjs":url.path()+"/peerjs");
        QUrlQuery query; query.addQueryItem("key","peerjs"); query.addQueryItem("id",token()); query.addQueryItem("token",token()); query.addQueryItem("version","1.5.2"); url.setQuery(query);
        session=s; s->socket->open(url.toString(QUrl::FullyEncoded).toStdString()); timeout.start(30000); heartbeat.start(); emit statusChanged(tr("Web版に接続しています…"));
        return true;
    } catch (const std::exception &) { disconnectPeer(); *error=tr("接続を開始できませんでした。"); return false; }
}

void PeerSync::disconnectPeer() {
    timeout.stop(); heartbeat.stop(); sendTimer.stop(); transferTimeout.stop(); outgoing.close(); incoming.reset(); receiving=false;
    const bool wasOnline=online; online=false; auto old=std::move(session);
    if (old) {
        old->active=false;
        if (old->channel) { old->channel->resetCallbacks(); old->channel->close(); }
        if (old->peer) { old->peer->resetCallbacks(); old->peer->close(); }
        if (old->socket) { old->socket->resetCallbacks(); old->socket->close(); }
    }
    if (wasOnline) emit connectedChanged(false);
}

void PeerSync::fail(const QString &message) { disconnectPeer(); emit statusChanged(message); }

bool PeerSync::sendMessage(const QVariantMap &message) {
    auto s=session; if (!s || !s->active || !online || !s->channel->isOpen()) return false;
    QString error; QList<QByteArray> packets;
    if (!PeerBinaryPack::frames(message,nextChunkId++,&packets,&error)) return false;
    try { for (const auto &packet:packets) s->channel->send(reinterpret_cast<const rtc::byte*>(packet.constData()),size_t(packet.size())); }
    catch (const std::exception &) { return false; }
    return true;
}

bool PeerSync::sendPage(int index,int total) {
    if (index<0 || total<=0 || index>=total) return false;
    return sendMessage({{"type","page-change-from-guest"},{"pageIndex",index},{"totalPages",total}});
}

bool PeerSync::sendFile(const QString &path,const QString &name,const QString &mime,QString *error) {
    if (!online || outgoing.isOpen() || receiving) { *error=tr("接続されていないか、別の楽譜を転送中です。"); return false; }
    if (safeName(name).isEmpty() || suffixFor(mime).isEmpty()) { *error=tr("この形式の楽譜は送信できません。"); return false; }
    outgoing.setFileName(path);
    if (!outgoing.open(QIODevice::ReadOnly)) { *error=tr("楽譜を読み込めません。"); return false; }
    outgoingSize=outgoing.size(); outgoingSent=0;
    if (outgoingSize<=0 || outgoingSize>MaxFileBytes || !sendMessage({{"type","file-start"},{"fileName",safeName(name)},{"fileType",mime},{"totalSize",outgoingSize}})) {
        outgoing.close(); *error=tr("楽譜を送信できません。サイズは128 MB以下にしてください。"); return false;
    }
    transferTimeout.start(60000); sendTimer.start(); emit progress(tr("楽譜を送信しています…")); return true;
}

void PeerSync::sendNextChunk() {
    auto s=session; if (!s || !online || !outgoing.isOpen()) { sendTimer.stop(); outgoing.close(); return; }
    if (s->channel->bufferedAmount()>512*1024) return;
    if (outgoingSent==outgoingSize) {
        sendTimer.stop(); transferTimeout.stop(); const QString path=outgoing.fileName(); outgoing.close(); if (!sendMessage({{"type","file-end"}})) { fail(tr("楽譜を送信できませんでした。")); return; }
        emit fileSent(path);
        emit progress(tr("楽譜を送信しました。")); return;
    }
    const QByteArray chunk=outgoing.read(qMin<qint64>(FileChunkBytes,outgoingSize-outgoingSent));
    if (chunk.isEmpty() || !sendMessage({{"type","file-chunk"},{"chunk",chunk}})) { fail(tr("楽譜を送信できませんでした。")); return; }
    outgoingSent+=chunk.size(); transferTimeout.start(60000); emit progress(tr("楽譜を送信中 %1%").arg(outgoingSent*100/outgoingSize));
}

void PeerSync::handleMessage(const QVariantMap &message) {
    const QString type=message.value("type").toString();
    if (type=="page-change" || type=="view-sync") {
        bool pageOk=false,totalOk=false; const qint64 page=message.value("pageIndex").toLongLong(&pageOk), total=message.value("totalPages").toLongLong(&totalOk);
        if (pageOk && totalOk && total>0 && total<=100000 && page>=0 && page<total) emit pageReceived(int(page),int(total));
        return;
    }
    if (type=="file-start") {
        if (outgoing.isOpen() || receiving) { fail(tr("楽譜の同時転送はできません。再接続してからお試しください。")); return; }
        bool ok=false; const qint64 size=message.value("totalSize").toLongLong(&ok); const QString mime=message.value("fileType").toString(), name=safeName(message.value("fileName").toString()), suffix=suffixFor(mime);
        if (!ok || size<=0 || size>MaxFileBytes || name.isEmpty() || suffix.isEmpty()) { fail(tr("受信した楽譜の形式またはサイズが不正です。")); return; }
        incoming=std::make_unique<QTemporaryFile>(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath("supersheets-XXXXXX"+suffix));
        if (!incoming->open()) { incoming.reset(); fail(tr("受信ファイルを一時保存できません。")); return; }
        incomingName=name; incomingType=mime; incomingSize=size; incomingReceived=0; receiving=true; transferTimeout.start(60000); emit progress(tr("楽譜を受信しています…")); return;
    }
    if (type=="file-chunk" && receiving) {
        const QVariant item=message.value("chunk"); const QByteArray bytes=item.toByteArray();
        if (item.metaType().id()!=QMetaType::QByteArray || bytes.isEmpty() || bytes.size()>FileChunkBytes || bytes.size()>incomingSize-incomingReceived || incoming->write(bytes)!=bytes.size()) { fail(tr("楽譜の受信に失敗しました。")); return; }
        incomingReceived+=bytes.size(); transferTimeout.start(60000); emit progress(tr("楽譜を受信中 %1%").arg(incomingReceived*100/incomingSize)); return;
    }
    if (type=="file-end" && receiving) {
        if (incomingReceived!=incomingSize || !incoming->flush()) { fail(tr("楽譜を最後まで受信できませんでした。")); return; }
        transferTimeout.stop(); incoming->close(); receiving=false; const QString path=incoming->fileName();
        emit fileReceived(path,incomingName,incomingType); incoming.reset(); emit progress(tr("楽譜を受信しました。"));
    }
    if (type=="file") {
        const QVariant data=message.value("data");
        if (data.metaType().id()!=QMetaType::QByteArray) { fail(tr("受信データが不正です。")); return; }
        const QByteArray bytes=data.toByteArray();
        handleMessage({{"type","file-start"},{"fileName",message.value("fileName")},{"fileType",message.value("fileType")},{"totalSize",bytes.size()}});
        for (qsizetype offset=0;receiving && offset<bytes.size();offset+=FileChunkBytes) handleMessage({{"type","file-chunk"},{"chunk",bytes.mid(offset,FileChunkBytes)}});
        if (receiving) handleMessage({{"type","file-end"}});
    }
}
