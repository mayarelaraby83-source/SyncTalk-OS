#pragma once
#include "LocalChannel.h"
#include "TcpServer.h"
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <deque>

class QLockFile;
class QTcpSocket;
#ifdef _WIN32
class QWinEventNotifier;
#else
class QSocketNotifier;
#endif

enum class ConnectionState { Disconnected, Initializing, WaitingForPeer, Connected, Error };

struct ChatConfig {
    bool local = false;
    bool host = false;
    QString name;
    QString address;
    quint16 port = 8080;
};

class ChatSession : public QObject {
    Q_OBJECT
public:
    explicit ChatSession(QObject* parent = nullptr);
    ~ChatSession() override;
    void open(const ChatConfig& config);
    void close();
    QString send(const QString& text);
    bool connected() const { return state_ == ConnectionState::Connected; }
    bool active() const { return connected() || state_ == ConnectionState::WaitingForPeer || state_ == ConnectionState::Initializing; }
    QString statusText() const;
    bool workerRunning() const { return server_.running(); }
    const ChatConfig& config() const { return config_; }
    QStringList members() const { return members_; }
    std::optional<RingSnapshot> ring();
    std::optional<RingSnapshot> incomingRing();
    int pendingCount() const { return static_cast<int>(pending_.size()); }
    unsigned peers() const { return server_.peers(); }
    unsigned long long forwarded() const { return server_.forwarded(); }

signals:
    void ready();
    void submitted(const QString& text);
    void ended(const QString& reason);
    void received(const QString& sender, const QString& message);
    void rosterChanged();
    void stateChanged();

private:
    void openLocal();
    void tickLocal(bool checkLease);
    void readNetwork();
    void end(const QString& reason, bool failure = true);
    void setState(ConnectionState state);
    void setLocalPeer(const QString& name);

    ChatConfig config_;
    ConnectionState state_ = ConnectionState::Disconnected;
    TcpServer server_;
    QTcpSocket* socket_ = nullptr;
    QTimer deadline_;
    QTimer localTimer_;
    QTimer retryTimer_;
    std::deque<Message> pending_;
    int leaseTicks_ = 0;
    QString roomPath_;
    QString guestPath_;
    QString peerName_;
    bool helloPending_ = false;
    QStringList members_;
    std::unique_ptr<QLockFile> lease_;
    std::unique_ptr<LocalChannel> channel_;
#ifdef _WIN32
    std::unique_ptr<QWinEventNotifier> notifier_;
#else
    std::unique_ptr<QSocketNotifier> notifier_;
#endif
};
