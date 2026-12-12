#include "ChatSession.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QHostAddress>
#ifdef _WIN32
#include <QWinEventNotifier>
#else
#include <QSocketNotifier>
#endif
#include <QStandardPaths>
#include <QTcpSocket>
#include <QUuid>
#include <cstring>
#include <stdexcept>

namespace {
Message frame(const QByteArray& sender, const QByteArray& text) {
    Message result{};
    std::memcpy(result.sender, sender.constData(), static_cast<std::size_t>(sender.size()));
    std::memcpy(result.text, text.constData(), static_cast<std::size_t>(text.size()));
    return result;
}

std::unique_ptr<QLockFile> leaseFile(const QString& path) {
    auto lock = std::make_unique<QLockFile>(path);
    lock->setStaleLockTime(0);
    return lock;
}

QString textOf(const char* bytes) { return QString::fromUtf8(bytes); }
}

ChatSession::ChatSession(QObject* parent) : QObject(parent) {
    deadline_.setSingleShot(true);
    localTimer_.setInterval(25);
    retryTimer_.setInterval(100);
    connect(&retryTimer_, &QTimer::timeout, this, [this] {
        if (!channel_ || !connected()) return;
        while (!pending_.empty() && channel_->send(pending_.front())) {
            const auto text = textOf(pending_.front().text);
            pending_.pop_front();
            emit submitted(text);
        }
        if (pending_.empty()) retryTimer_.stop();
    });
    connect(&deadline_, &QTimer::timeout, this, [this] { end(tr("Connection timed out.")); });
    connect(&localTimer_, &QTimer::timeout, this, [this] { tickLocal(true); });
}

ChatSession::~ChatSession() { close(); }

void ChatSession::open(const ChatConfig& config) {
    close();
    config_ = config;
    setState(ConnectionState::Initializing);
    const auto name = config.name.toUtf8();
    if (config.name.trimmed().isEmpty() || name.size() >= USER_SIZE
        || name.startsWith('$') || name.contains('\0')) {
        end(tr("Enter a name of 1–31 UTF-8 bytes that does not start with $."));
        return;
    }
    members_ = {config.name};
    if (config.local) {
        try {
            openLocal();
        } catch (const std::exception& failure) {
            end(textOf(failure.what()));
        }
        return;
    }
    if (!config.host) {
        static const QRegularExpression hostname(
            QStringLiteral(R"(^[a-zA-Z0-9](?:[a-zA-Z0-9.-]*[a-zA-Z0-9])?$)"));
        static const QRegularExpression numeric(QStringLiteral(R"(^[0-9.]+$)"));
        if (QHostAddress(config.address).isNull()
            && (!hostname.match(config.address).hasMatch() || numeric.match(config.address).hasMatch())) {
            end(tr("Enter a valid server IP address or hostname."));
            return;
        }
    }
    if (config.host && !server_.start(config.port)) {
        end(tr("Could not listen on port %1.").arg(config.port));
        return;
    }

    socket_ = new QTcpSocket(this);
    socket_->setReadBufferSize(64 * 1024);
    connect(socket_, &QTcpSocket::connected, this, [this] {
        deadline_.stop();
        const auto hello = frame("$hello", config_.name.toUtf8());
        if (socket_->write(reinterpret_cast<const char*>(&hello), sizeof hello) != sizeof hello) {
            end(tr("Could not register with the server."));
            return;
        }
        setState(ConnectionState::Connected);
        emit ready();
    });
    connect(socket_, &QTcpSocket::readyRead, this, &ChatSession::readNetwork);
    connect(socket_, &QTcpSocket::disconnected, this, [this] { end(tr("TCP connection closed."), false); });
    connect(socket_, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError error) {
                end(socket_->errorString(), error != QAbstractSocket::RemoteHostClosedError);
            });
    deadline_.start(5000);
    socket_->connectToHost(config.host ? QStringLiteral("127.0.0.1") : config.address, config.port);
}

void ChatSession::openLocal() {
    static const QRegularExpression allowed(QStringLiteral("^[a-zA-Z0-9_-]{1,30}$"));
    if (!allowed.match(config_.address).hasMatch())
        throw std::runtime_error("Use 1 to 30 letters, numbers, hyphens or underscores for the room.");
    const QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/rooms");
    const QString dir = qEnvironmentVariable("SYNCTALK_ROOM_DIR", defaultDir);
    if (!QDir().mkpath(dir)) throw std::runtime_error("Could not create the local rooms directory.");
    roomPath_ = dir + '/' + config_.address.toLower();
    auto hostLease = leaseFile(roomPath_ + ".host");
    QByteArray token;
    if (config_.host) {
        if (!hostLease->tryLock(0))
            throw std::runtime_error("A host already owns this room, or the lock cannot be written.");
        lease_ = std::move(hostLease);
        QFile::remove(roomPath_ + ".session");
        token = QUuid::createUuid().toString(QUuid::Id128).toLatin1();
        channel_ = std::make_unique<LocalChannel>(token.toStdString(), true);
        QSaveFile manifest(roomPath_ + ".session");
        const auto entry = QByteArray::number(QCoreApplication::applicationPid()) + '\n' + token;
        if (!manifest.open(QIODevice::WriteOnly) || manifest.write(entry) != entry.size() || !manifest.commit())
            throw std::runtime_error("Could not publish the local room.");
    } else {
        if (hostLease->tryLock(0))
            throw std::runtime_error("Start a host for this local room first.");
        QFile manifest(roomPath_ + ".session");
        if (!manifest.open(QIODevice::ReadOnly))
            throw std::runtime_error("The host has not published the room yet.");
        const auto record = manifest.read(64).split('\n');
        qint64 ownerPid = 0;
        QString ownerMachine, ownerProcess;
        if (record.size() != 2 || !hostLease->getLockInfo(&ownerPid, &ownerMachine, &ownerProcess)
            || record.first() != QByteArray::number(ownerPid))
            throw std::runtime_error("The local room is starting or has closed.");
        token = record.last();
    }
    guestPath_ = roomPath_ + '.' + QString::fromLatin1(token.toHex()) + ".guest";
    if (!config_.host) {
        lease_ = leaseFile(guestPath_);
        if (!lease_->tryLock(0))
            throw std::runtime_error("The guest seat is already occupied.");
        channel_ = std::make_unique<LocalChannel>(token.toStdString(), false);
        helloPending_ = true;
    }
#ifdef _WIN32
    notifier_ = std::make_unique<QWinEventNotifier>(channel_->notificationHandle(), this);
    connect(notifier_.get(), &QWinEventNotifier::activated, this, [this] { tickLocal(false); });
#else
    notifier_ = std::make_unique<QSocketNotifier>(channel_->notificationDescriptor(), QSocketNotifier::Read, this);
    connect(notifier_.get(), &QSocketNotifier::activated, this, [this] { tickLocal(false); });
#endif
    leaseTicks_ = 0;
    setState(ConnectionState::WaitingForPeer);
    localTimer_.start();
    emit ready();
}

void ChatSession::tickLocal(bool checkLease) {
    if (!channel_) return;
#ifndef _WIN32
    channel_->drainNotifications();
#endif
    if (helloPending_ && channel_->send(frame("$hello", config_.name.toUtf8()))) {
        helloPending_ = false;
        if (config_.host && !peerName_.isEmpty()) setState(ConnectionState::Connected);
    }
    for (int i = 0; i < MAX_MESSAGES; ++i) {
        const auto value = channel_->receive();
        if (!value) break;
        const auto sender = textOf(value->sender);
        if (sender == "$hello") {
            if (peerName_.isEmpty()) {
                setLocalPeer(textOf(value->text));
                if (config_.host) helloPending_ = true;
                else setState(ConnectionState::Connected);
            }
        } else if (sender == "$bye") {
            end(tr("The other process left the room."), false);
            return;
        } else if (!sender.startsWith('$')) {
            emit received(sender, textOf(value->text));
        }
    }
    if (!checkLease || ++leaseTicks_ < 20) return;
    leaseTicks_ = 0;
    if (config_.host && peerName_.isEmpty()) return;
    auto other = leaseFile(config_.host ? guestPath_ : roomPath_ + ".host");
    if (other->tryLock(0)) end(tr("The other process left the room."), false);
}

void ChatSession::setLocalPeer(const QString& name) {
    peerName_ = name;
    members_ = {config_.name, name};
    emit rosterChanged();
}

void ChatSession::readNetwork() {
    bool rosterUpdated = false;
    while (socket_ && socket_->bytesAvailable() >= static_cast<qint64>(sizeof(Message))) {
        Message value{};
        if (socket_->read(reinterpret_cast<char*>(&value), sizeof value) != sizeof value) {
            end(tr("Could not read a full TCP frame."));
            return;
        }
        value.sender[USER_SIZE - 1] = '\0';
        value.text[TEXT_SIZE - 1] = '\0';
        const auto sender = textOf(value.sender);
        if (sender == "$roster") {
            members_.clear();
            rosterUpdated = true;
        } else if (sender == "$member") {
            members_.append(textOf(value.text));
            rosterUpdated = true;
        } else if (!sender.startsWith('$')) {
            emit received(sender, textOf(value.text));
        }
    }
    if (rosterUpdated) emit rosterChanged();
}

QString ChatSession::send(const QString& text) {
    if (!connected()) return tr("Wait for the connection before sending.");
    const auto payload = text.toUtf8();
    if (text.trimmed().isEmpty() || payload.size() >= TEXT_SIZE || payload.contains('\0'))
        return tr("Use 1–255 UTF-8 bytes and enter at least one non-space character.");
    const auto value = frame(config_.name.toUtf8(), payload);
    if (channel_) {
        if (peerName_.isEmpty()) return tr("Waiting for the other process to join.");
        if (!pending_.empty() || !channel_->send(value)) {
            if (pending_.size() >= 64) return tr("Pending queue is full. Try again shortly.");
            pending_.push_back(value);
            if (!retryTimer_.isActive()) retryTimer_.start();
            return {};
        }
    } else {
        if (!socket_ || socket_->state() != QAbstractSocket::ConnectedState)
            return tr("The TCP connection has closed.");
        if (socket_->bytesToWrite() >= 64 * 1024) return tr("The TCP send queue is full. Try again.");
        if (socket_->write(reinterpret_cast<const char*>(&value), sizeof value) != sizeof value)
            return tr("Could not queue the message for sending.");
    }
    emit submitted(text);
    return {};
}

std::optional<RingSnapshot> ChatSession::incomingRing() {
    return channel_ ? channel_->incomingSnapshot() : std::nullopt;
}

std::optional<RingSnapshot> ChatSession::ring() {
    return channel_ ? channel_->outgoingSnapshot() : std::nullopt;
}

QString ChatSession::statusText() const {
    switch (state_) {
    case ConnectionState::Initializing: return tr("Initializing");
    case ConnectionState::WaitingForPeer: return tr("Waiting for peer");
    case ConnectionState::Connected: return tr("Connected");
    case ConnectionState::Error: return tr("Error");
    case ConnectionState::Disconnected: return tr("Disconnected");
    }
    return {};
}

void ChatSession::setState(ConnectionState state) {
    if (state_ == state) return;
    state_ = state;
    emit stateChanged();
}

void ChatSession::end(const QString& reason, bool failure) {
    const int dropped = pendingCount();
    close();
    if (failure) setState(ConnectionState::Error);
    emit ended(dropped ? reason + tr(" %1 pending message(s) were not submitted.").arg(dropped) : reason);
}

void ChatSession::close() {
    deadline_.stop();
    localTimer_.stop();
    retryTimer_.stop();
    pending_.clear();
    if (socket_) {
        auto* previous = socket_;
        socket_ = nullptr;
        previous->disconnect(this);
        previous->abort();
        previous->deleteLater();
    }
    server_.stop();
    if (notifier_) {
        notifier_->setEnabled(false);
        notifier_.release()->deleteLater();
    }
    if (channel_) {
        channel_->send(frame("$bye", ""));
        channel_.reset();
    }
    if (config_.host && lease_ && !roomPath_.isEmpty()) QFile::remove(roomPath_ + ".session");
    lease_.reset();
    roomPath_.clear();
    guestPath_.clear();
    peerName_.clear();
    helloPending_ = false;
    members_.clear();
    setState(ConnectionState::Disconnected);
}

