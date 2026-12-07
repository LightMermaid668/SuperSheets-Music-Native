#pragma once

#include <QObject>
#include <QFile>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrl>
#include <memory>
#include <functional>

// Connects as a guest to the existing Web application's PeerJS host.
class PeerSync : public QObject {
    Q_OBJECT
    struct Session;
    struct Dispatch;
    std::shared_ptr<Session> session;
    std::shared_ptr<Dispatch> dispatch;
    QTimer timeout, heartbeat, sendTimer, transferTimeout;
    std::unique_ptr<QTemporaryFile> incoming;
    QFile outgoing;
    QString incomingName, incomingType;
    qint64 incomingSize=0, incomingReceived=0, outgoingSize=0, outgoingSent=0, nextChunkId=1;
    bool online=false, receiving=false;
    void handleMessage(const QVariantMap &message);
    bool sendMessage(const QVariantMap &message);
    void fail(const QString &message);
    void sendNextChunk();
    static void post(const std::weak_ptr<Dispatch> &dispatch, std::function<void(PeerSync &)> fn);
public:
    explicit PeerSync(QObject *parent=nullptr);
    ~PeerSync() override;
    bool connectTo(const QString &host, QString *error, const QUrl &signaling=QUrl(QStringLiteral("wss://0.peerjs.com/")));
    void disconnectPeer();
    bool isConnected() const { return online; }
    bool sendPage(int index, int total);
    bool sendFile(const QString &path, const QString &name, const QString &mime, QString *error);
signals:
    void statusChanged(const QString &text);
    void connectedChanged(bool connected);
    void pageReceived(int page, int totalPages);
    // This path is a temporary file and must be consumed synchronously.
    void fileReceived(const QString &path, const QString &name, const QString &mime);
    void fileSent(const QString &path);
    void progress(const QString &text);
};
