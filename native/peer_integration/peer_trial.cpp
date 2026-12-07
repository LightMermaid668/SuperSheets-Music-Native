#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <rtc/rtc.hpp>
#include "peer_binarypack.h"
#include <iostream>
#include <memory>

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv); rtc::InitLogger(rtc::LogLevel::Warning);
    auto ws=std::make_shared<rtc::WebSocket>(); rtc::Configuration config; config.disableAutoNegotiation=true; auto pc=std::make_shared<rtc::PeerConnection>(config);
    auto reassembler=std::make_shared<PeerBinaryPack::Reassembler>();
    const QString peer="testhost", connection="dc_native_test"; int result=1;
    auto signal=[ws,peer](const QString &type,const QJsonObject &payload) {
        const auto text=QJsonDocument(QJsonObject{{"type",type},{"dst",peer},{"payload",payload}}).toJson(QJsonDocument::Compact);
        ws->send(text.toStdString());
    };
    pc->onLocalDescription([=](rtc::Description desc) {
        std::cerr<<"local offer"<<std::endl;
        const QJsonObject sdp{{"type","offer"},{"sdp",QString::fromStdString(std::string(desc))}};
        signal("OFFER",{{"type","data"},{"connectionId",connection},{"label",connection},{"serialization","binary"},{"reliable",true},{"sdp",sdp}});
    });
    pc->onLocalCandidate([=](rtc::Candidate candidate) {
        std::cerr<<"local candidate"<<std::endl;
        signal("CANDIDATE",{{"type","data"},{"connectionId",connection},{"candidate",QJsonObject{{"candidate",QString::fromStdString(candidate.candidate())},{"sdpMid",QString::fromStdString(candidate.mid())},{"sdpMLineIndex",0}}}});
    });
    auto dc=pc->createDataChannel(connection.toStdString());
    dc->onOpen([dc] {
        std::cerr<<"data channel open"<<std::endl;
        QString error; QList<QByteArray> packets;
        const QList<QVariantMap> messages{
            {{"type","page-change-from-guest"},{"pageIndex",3},{"totalPages",12}},
            {{"type","file-start"},{"fileName","native.pdf"},{"fileType","application/pdf"},{"totalSize",65536}},
            {{"type","file-chunk"},{"chunk",QByteArray(65536,'z')}},
            {{"type","file-end"}}
        };
        qint64 id=1;
        for (const auto &message:messages) {
            if (!PeerBinaryPack::frames(message,id++,&packets,&error)) { std::cerr<<error.toStdString()<<std::endl; return; }
            for (const auto &packet:packets) dc->send(reinterpret_cast<const rtc::byte*>(packet.constData()),size_t(packet.size()));
        }
    });
    struct ReceiveState { QMutex mutex; bool page=false; bool start=false; bool file=false; QByteArray bytes; };
    auto state=std::make_shared<ReceiveState>();
    dc->onMessage([&app,&result,reassembler,state](rtc::binary bytes) {
        QMutexLocker lock(&state->mutex);
        const QByteArray packet(reinterpret_cast<const char*>(bytes.data()),qsizetype(bytes.size())); QVariantMap data; QString error;
        const auto status=reassembler->receive(packet,&data,&error);
        if (status==PeerBinaryPack::Reassembler::Result::Error) { std::cerr<<error.toStdString()<<std::endl; return; }
        if (status!=PeerBinaryPack::Reassembler::Result::Ready) return;
        const QString type=data.value("type").toString();
        if (type=="page-change" && data.value("pageIndex").toInt()==4) state->page=true;
        else if (type=="file-start" && data.value("fileName").toString()=="browser.pdf" && data.value("totalSize").toInt()==65536) { state->start=true; state->bytes.clear(); }
        else if (type=="file-chunk" && state->start && state->bytes.size()+data.value("chunk").toByteArray().size()<=65536) state->bytes.append(data.value("chunk").toByteArray());
        else if (type=="file-end" && state->start) state->file=state->bytes==QByteArray(65536,'a');
        if (state->page && state->file) {
            std::cout<<"native-received-page-and-file"<<std::endl;
            QMetaObject::invokeMethod(&app,[&app,&result] { result=0; app.quit(); },Qt::QueuedConnection);
        }
    },[](rtc::string) {});
    ws->onMessage([](rtc::binary) {},[=](rtc::string message) {
        const auto root=QJsonDocument::fromJson(QByteArray::fromStdString(message)).object(); const auto type=root.value("type").toString(); const auto payload=root.value("payload").toObject();
        std::cerr<<"signaling "<<type.toStdString()<<std::endl;
        try {
            if (type=="ANSWER") { const auto sdp=payload.value("sdp").toObject(); pc->setRemoteDescription(rtc::Description(sdp.value("sdp").toString().toStdString(),"answer")); }
            else if (type=="CANDIDATE") { const auto c=payload.value("candidate").toObject(); pc->addRemoteCandidate(rtc::Candidate(c.value("candidate").toString().toStdString(),c.value("sdpMid").toString().toStdString())); }
        } catch (const std::exception &e) { std::cerr<<e.what()<<std::endl; }
    });
    ws->onError([](rtc::string error) { std::cerr<<"websocket: "<<error<<std::endl; });
    pc->onStateChange([](rtc::PeerConnection::State state) { std::cerr<<"pc state "<<int(state)<<std::endl; });
    pc->onIceStateChange([](rtc::PeerConnection::IceState state) { std::cerr<<"ice state "<<int(state)<<std::endl; });
    pc->onGatheringStateChange([](rtc::PeerConnection::GatheringState state) { std::cerr<<"gathering "<<int(state)<<std::endl; });
    ws->onOpen([=] { std::cerr<<"websocket open"<<std::endl; pc->setLocalDescription(); });
    ws->open("ws://127.0.0.1:3967/peerjs?key=peerjs&id=testnative&token=testing&version=1.5.2");
    QTimer heartbeat; QObject::connect(&heartbeat,&QTimer::timeout,&app,[ws] { if (ws->isOpen()) ws->send(std::string("{\"type\":\"HEARTBEAT\"}")); }); heartbeat.start(5000);
    QTimer::singleShot(20000,&app,&QCoreApplication::quit); app.exec(); dc->close(); pc->close(); ws->close(); return result;
}
