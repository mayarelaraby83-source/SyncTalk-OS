#include "MainWindow.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QAbstractButton>
#include <QPushButton>
#include <QProcess>
#include <QSettings>
#include <QSpinBox>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QThread>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {
void waitFor(const char* phase, const std::function<bool()>& condition) {
    QElapsedTimer deadline;
    deadline.start();
    while (!condition() && deadline.elapsed() < 4500) {
        QApplication::processEvents();
        QThread::msleep(5);
    }
    if (!condition()) throw std::runtime_error(std::string("GUI timed out during ") + phase);
}

void click(MainWindow& window, const QString& prefix) {
    for (auto* button : window.findChildren<QPushButton*>()) {
        if (button->isVisible() && button->text().contains(prefix)) {
            button->click();
            QApplication::processEvents();
            return;
        }
    }
    throw std::runtime_error(("Visible button missing: " + prefix).toStdString());
}

bool visibleText(MainWindow& window, const QString& text) {
    for (auto* label : window.findChildren<QLabel*>()) {
        if (label->isVisible() && label->text().contains(text)) return true;
    }
    return false;
}

void confirm(MainWindow& window, const QString& action, bool accept = true) {
    QTimer::singleShot(0, &window, [&window, accept] {
        for (auto* box : window.findChildren<QMessageBox*>()) {
            if (box->isVisible()) box->button(accept ? QMessageBox::Yes : QMessageBox::No)->click();
        }
    });
    click(window, action);
}

void capture(MainWindow& window, const QString& filename) {
    const auto path = qEnvironmentVariable("SYNCTALK_CAPTURE_DIR");
    if (!path.isEmpty() && !window.grab().save(path + '/' + filename))
        throw std::runtime_error("Could not save GUI capture");
}

void configure(MainWindow& window, bool local, bool host, int port) {
    window.show();
    QApplication::processEvents();
    if (local && host) capture(window, "welcome.png");
    click(window, "Get Started");
    if (local) click(window, "Local Chat");
    if (local && host) capture(window, "mode.png");
    click(window, "Next");
    window.findChild<QLineEdit*>("displayName")->setText(host ? "Mayar" : "Ahmed");
    window.findChild<QLineEdit*>("address")->setText(local ? "gui-test" : "127.0.0.1");
    window.findChild<QSpinBox*>()->setValue(port);
    if (host) click(window, "Host");
    click(window, "Connect");
    waitFor("opening session", [&] { return visibleText(window, local ? "Waiting for peer" : "Connected"); });
    if (local) {
        window.findChild<QLineEdit*>("composer")->setText("Cannot send before handshake");
        if (window.findChild<QPushButton*>("sendMessage")->isEnabled())
            throw std::runtime_error("Send enabled while Local Chat awaits a peer");
        window.findChild<QLineEdit*>("composer")->clear();
    }
}

void send(MainWindow& window, const QString& message) {
    window.findChild<QLineEdit*>("composer")->setText(message);
    click(window, "Send");
}

void exercise(bool local, int port) {
    std::cout << (local ? "Local Chat" : "Network Chat") << std::endl;
    MainWindow host, guest;
    configure(host, local, true, port);
    configure(guest, local, false, port);
    waitFor("roster handshake", [&] { return visibleText(host, "2 member") && visibleText(guest, "2 member"); });
    const auto first = QString::fromUtf8("أهلاً من SyncTalk 🌟");
    send(guest, first);
    waitFor("guest message", [&] { return visibleText(host, first); });
    send(host, "Great! Are we meeting tomorrow?");
    waitFor("host reply", [&] { return visibleText(guest, "Great! Are we meeting tomorrow?"); });
    auto* input = host.findChild<QLineEdit*>("composer");
    auto* sendButton = host.findChild<QPushButton*>("sendMessage");
    input->setText("   ");
    if (sendButton->isEnabled()) throw std::runtime_error("Whitespace can be sent");
    input->setText(QString(256, 'x'));
    if (sendButton->isEnabled()) throw std::runtime_error("Oversized input can be sent");
    if (!visibleText(host, "255 UTF-8 bytes")) throw std::runtime_error("Invalid length was not rejected");
    input->setText(QString::fromUtf8("ع"));
    if (!visibleText(host, "2 / 255") || visibleText(host, "bytes maximum"))
        throw std::runtime_error("UTF-8 counter or recovered validation is incorrect");
    input->clear();
    send(host, "Yes, see you at the library.");
    if (local) capture(host, "chat.png");
    click(host, "Active Users");
    if (!visibleText(host, "Ahmed") || !visibleText(host, "2 members"))
        throw std::runtime_error("Connected peers missing from Active Users");
    click(host, "System Monitor");
    waitFor("statistics", [&] { return visibleText(host, "Sent  2") && visibleText(host, "Received  1"); });
    if (local) {
        waitFor("ring monitor", [&] {
            auto* out = host.findChild<QLabel*>("outgoingRingStats");
            auto* in = host.findChild<QLabel*>("incomingRingStats");
            return out && in && out->text().contains("Peak:") && in->text().contains("Peak:")
                && out->text().contains("Writes: 3") && in->text().contains("Writes: 2");
        });
        capture(host, "monitor.png");
    }
    click(host, "Settings");
    confirm(host, "Disconnect", false);
    if (!visibleText(host, "Connected")) throw std::runtime_error("Cancel closed the session");
    confirm(host, "Disconnect");
    waitFor("disconnect", [&] { return visibleText(guest, local ? "other process left" : "closed"); });
}

void localGuest() {
    MainWindow guest;
    configure(guest, true, false, 8080);
    waitFor("cross-process guest roster", [&] { return visibleText(guest, "2 member"); });
    send(guest, "Guest process connected");
    waitFor("cross-process guest reply", [&] { return visibleText(guest, "Host process replied"); });
    send(guest, "Guest process received the reply");
    waitFor("cross-process guest disconnect", [&] { return visibleText(guest, "other process left"); });
}

void crossProcessLocal(bool abrupt) {
    MainWindow host;
    configure(host, true, true, 8080);
    QProcess guest;
    guest.setProcessChannelMode(QProcess::ForwardedChannels);
    guest.start(QCoreApplication::applicationFilePath(), {"--guest"});
    if (!guest.waitForStarted(3000)) throw std::runtime_error("Guest process could not start");
    try {
        waitFor("cross-process host receive", [&] { return visibleText(host, "Guest process connected"); });
        if (abrupt) {
            guest.kill();
            if (!guest.waitForFinished(5000)) throw std::runtime_error("Could not stop the guest");
            waitFor("abrupt peer exit", [&] { return visibleText(host, "other process left"); });
            click(host, "Connect");
            waitFor("reopen room", [&] { return visibleText(host, "Waiting for peer"); });
            confirm(host, "Disconnect");
            return;
        }
        send(host, "Host process replied");
        waitFor("cross-process acknowledgement", [&] { return visibleText(host, "Guest process received the reply"); });
        confirm(host, "Disconnect");
        if ((guest.state() != QProcess::NotRunning && !guest.waitForFinished(5000))
            || guest.exitStatus() != QProcess::NormalExit || guest.exitCode() != 0)
            throw std::runtime_error("Guest process failed to observe the disconnect");
    } catch (...) {
        if (guest.state() != QProcess::NotRunning) {
            guest.kill();
            guest.waitForFinished(3000);
        }
        throw;
    }
}
void switchModes(int port) {
    MainWindow window;
    configure(window, true, true, port);
    confirm(window, "Switch Mode");
    click(window, "Next");
    click(window, "Connect");
    waitFor("switch to network", [&] { return visibleText(window, "Network Mode"); });
    confirm(window, "Switch Mode");
    click(window, "Next");
    click(window, "Connect");
    waitFor("switch back to local", [&] { return visibleText(window, "Waiting for peer"); });
    confirm(window, "Home");
    click(window, "Get Started");
    click(window, "Next");
    click(window, "Connect");
    waitFor("reconnect from home", [&] { return visibleText(window, "Waiting for peer"); });
    confirm(window, "Disconnect");
    click(window, "Back");
    click(window, "Network Chat");
    click(window, "Next");
    click(window, "Join");
    window.findChild<QLineEdit*>("address")->setText("256.1.2.3");
    click(window, "Connect");
    if (!visibleText(window, "valid server IP")) throw std::runtime_error("Invalid IPv4 was not rejected");
}

}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("SyncTalkTest");
    app.setApplicationName("SyncTalkTest");
    app.setStyle("Fusion");
    QTemporaryDir sandbox;
    if (!sandbox.isValid()) return 1;
    if (qEnvironmentVariableIsEmpty("SYNCTALK_ROOM_DIR"))
        qputenv("SYNCTALK_ROOM_DIR", sandbox.path().toUtf8());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, sandbox.path());
    QFile style(":/synctalk.qss");
    if (!style.open(QIODevice::ReadOnly)) return 1;
    app.setStyleSheet(QString::fromUtf8(style.readAll()));
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)) return 1;
    const auto port = probe.serverPort();
    probe.close();
    try {
        if (app.arguments().contains("--guest")) {
            localGuest();
            return 0;
        }
        if (app.arguments().contains("--cross-process")) {
            crossProcessLocal(false);
            crossProcessLocal(true);
            std::cout << "Independent Qt processes joined, exchanged messages and disconnected\n";
            return 0;
        }
        exercise(true, port);
        exercise(false, port);
        switchModes(port);
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
    std::cout << "Both wizard and chat paths, UTF-8, input validation, live statistics and disconnect passed\n";
}
