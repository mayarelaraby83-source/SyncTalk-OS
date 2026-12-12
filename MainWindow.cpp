#include "MainWindow.h"
#include "Visuals.h"
#include "ModeTile.h"
#include "Icons.h"
#include <QCloseEvent>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QTextStream>
#include <QProgressBar>
#include <QMessageBox>
#include <QFontMetrics>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {
QLabel* label(const QString& text, const char* role = "") {
    auto* item = new QLabel(text);
    item->setTextFormat(Qt::PlainText);
    item->setWordWrap(true);
    item->setProperty("role", role);
    return item;
}

QPushButton* button(const QString& text, const char* role = "", const QString& icon = {}) {
    auto* item = new QPushButton(text);
    item->setProperty("role", role);
    item->setCursor(Qt::PointingHandCursor);
    if (!icon.isEmpty()) {
        item->setIcon(syncIcon(icon, qstrcmp(role, "primary") == 0 ? QColor(Qt::white) : QColor()));
        item->setIconSize(QSize(18, 18));
    }
    return item;
}

QFrame* panel(const char* role = "panel") {
    auto* item = new QFrame;
    item->setProperty("role", role);
    return item;
}

void setMargins(QLayout* layout, int margin, int gap) {
    layout->setContentsMargins(margin, margin, margin, margin);
    layout->setSpacing(gap);
}

QWidget* brand() {
    auto* mark = new QWidget;
    auto* row = new QHBoxLayout(mark);
    setMargins(row, 0, 7);
    auto* icon = new QLabel;
    icon->setPixmap(syncIcon("logo").pixmap(33, 33));
    row->addWidget(icon);
    row->addWidget(label("SyncTalk", "brand"));
    row->addStretch();
    return mark;
}

QLabel* avatar(const QString& text) {
    auto* item = label(text, "avatar");
    item->setAlignment(Qt::AlignCenter);
    item->setFixedSize(38, 38);
    return item;
}
}

MainWindow::MainWindow() {
    setWindowTitle("SyncTalk");
    setWindowIcon(syncIcon("logo"));
    setMinimumSize(900, 650);
    resize(1200, 820);
    pages_ = new QStackedWidget;
    auto* outer = new QVBoxLayout(this);
    setMargins(outer, 0, 0);
    outer->addWidget(pages_);

    pages_->addWidget(makeWelcome());
    pages_->addWidget(makeWizard());
    pages_->addWidget(makeWorkspace());

    connect(&session_, &ChatSession::ready, this, &MainWindow::beginWorkspace);
    connect(&session_, &ChatSession::ended, this, [this](const QString& reason) {
        statsTimer_.stop();
        connect_->setEnabled(true);
        wizard_->setCurrentIndex(1);
        steps_->setText(tr("✓   Choose mode\n\n❷   Configure\n\n③   Connect"));
        formError_->setText(reason);
        connectionState_->setText(session_.statusText());
        pages_->setCurrentIndex(1);
    });
    connect(&session_, &ChatSession::submitted, this, [this](const QString& text) {
        ++sent_;
        addMessage(session_.config().name, text, true);
        if (sendError_->text().startsWith(tr("Pending:")))
            sendError_->setText(session_.pendingCount() ? tr("Pending: %1 message(s), retrying automatically.").arg(session_.pendingCount()) : QString());
    });
    connect(&session_, &ChatSession::received, this, [this](const QString& sender, const QString& text) {
        ++received_;
        addMessage(sender, text, false);
    });
    connect(&session_, &ChatSession::rosterChanged, this, &MainWindow::refreshRoster);
    connect(&session_, &ChatSession::stateChanged, this, [this] {
        connectionState_->setText(session_.statusText());
        refreshRoster();
    });
    connect(&statsTimer_, &QTimer::timeout, this, &MainWindow::refreshMonitor);
}

QWidget* MainWindow::makeWelcome() {
    auto* page = panel("hero");
    auto* row = new QHBoxLayout(page);
    setMargins(row, 48, 24);
    auto* copy = new QVBoxLayout;
    copy->setSpacing(15);
    copy->addStretch();
    auto* mark = new QLabel;
    mark->setPixmap(syncIcon("logo").pixmap(68, 68));
    copy->addWidget(mark, 0, Qt::AlignLeft);
    auto* title = label("", "heroTitle");
    title->setTextFormat(Qt::RichText);
    title->setText("Sync<span style='color:#c08aff'>Talk</span>");
    copy->addWidget(title);
    copy->addWidget(label(tr("Chat. Connect. Synchronize."), "heroTagline"));
    copy->addWidget(label(tr("An Operating Systems chat application with two communication modes."), "heroCopy"));
    auto* modes = new QHBoxLayout;
    modes->setSpacing(10);
    for (const auto& info : {qMakePair(tr("Network Chat"), tr("TCP sockets · Worker thread")),
                             qMakePair(tr("Local Chat"), tr("Shared memory · Semaphores"))}) {
        auto* tile = panel("heroCard");
        auto* body = new QVBoxLayout(tile);
        setMargins(body, 15, 5);
        auto* glyph = new QLabel;
        glyph->setPixmap(syncIcon(info.first == tr("Network Chat") ? "network" : "local", QColor("#c4bcff")).pixmap(30, 30));
        body->addWidget(glyph);
        body->addWidget(label(info.first, "heroTileTitle"));
        body->addWidget(label(info.second, "heroCopy"));
        modes->addWidget(tile);
    }
    copy->addLayout(modes);
    auto* start = button(tr("Get Started   →"), "primary");
    start->setMinimumWidth(174);
    connect(start, &QPushButton::clicked, this, [this] { pages_->setCurrentIndex(1); });
    copy->addSpacing(8);
    copy->addWidget(start, 0, Qt::AlignLeft);
    copy->addStretch();
    row->addLayout(copy, 5);
    row->addWidget(new WelcomeArt, 4);
    return page;
}

QWidget* MainWindow::makeWizard() {
    QSettings settings;
    auto* page = panel("canvas");
    auto* row = new QHBoxLayout(page);
    setMargins(row, 24, 20);
    auto* rail = new QVBoxLayout;
    rail->addWidget(brand());
    rail->addSpacing(30);
    steps_ = label(tr("❶   Choose mode\n\n②   Configure\n\n③   Connect"), "steps");
    steps_->setMinimumWidth(150);
    rail->addWidget(steps_);
    rail->addStretch();
    auto* home = button(tr("Home"), "soft", "home");
    connect(home, &QPushButton::clicked, this, [this] { leaveSession(ExitTarget::Home); });
    rail->addWidget(home);
    auto* back = button(tr("Back"), "soft", "back");
    connect(back, &QPushButton::clicked, this, [this] {
        if (wizard_->currentIndex() == 2) {
            leaveSession(ExitTarget::Configure);
            return;
        }
        formError_->clear();
        if (wizard_->currentIndex() == 1) {
            wizard_->setCurrentIndex(0);
            steps_->setText(tr("❶   Choose mode\n\n②   Configure\n\n③   Connect"));
        } else {
            pages_->setCurrentIndex(0);
        }
    });
    rail->addWidget(back, 0, Qt::AlignLeft);
    row->addLayout(rail);
    auto* shell = panel("wizard");
    auto* shellLayout = new QVBoxLayout(shell);
    setMargins(shellLayout, 30, 8);
    wizard_ = new QStackedWidget;
    shellLayout->addWidget(wizard_);
    row->addWidget(shell, 1);

    auto* modes = new QWidget;
    auto* modeLayout = new QVBoxLayout(modes);
    modeLayout->setSpacing(12);
    modeLayout->addStretch();
    auto* modeTitle = label(tr("Choose Communication Mode"), "heading");
    auto* modeSubtitle = label(tr("Select how you want to chat"), "muted");
    modeTitle->setAlignment(Qt::AlignCenter);
    modeSubtitle->setAlignment(Qt::AlignCenter);
    modeLayout->addWidget(modeTitle);
    modeLayout->addWidget(modeSubtitle);
    auto* tiles = new QHBoxLayout;
    tiles->setSpacing(15);
    networkCard_ = new ModeTile(tr("Network Chat"), tr("Chat between devices over TCP"), false);
    localCard_ = new ModeTile(tr("Local Chat"), tr("Shared memory and semaphores"), true);
    auto* group = new QButtonGroup(modes);
    for (auto* tile : {networkCard_, localCard_}) {
        group->addButton(tile);
        tiles->addWidget(tile);
    }
    networkCard_->setChecked(true);
    connect(networkCard_, &QPushButton::clicked, this, [this] { chooseMode(false); });
    connect(localCard_, &QPushButton::clicked, this, [this] { chooseMode(true); });
    modeLayout->addSpacing(10);
    modeLayout->addLayout(tiles);
    modeLayout->addStretch();
    auto* next = button(tr("Next   →"), "primary");
    connect(next, &QPushButton::clicked, this, &MainWindow::configure);
    modeLayout->addWidget(next, 0, Qt::AlignRight);
    wizard_->addWidget(modes);

    auto* form = new QWidget;
    auto* fields = new QVBoxLayout(form);
    fields->setSpacing(12);
    fields->addWidget(label(tr("Configure your session"), "heading"));
    name_ = new QLineEdit(settings.value("name").toString());
    name_->setObjectName("displayName");
    name_->setPlaceholderText(tr("Display name"));
    auto* nameLabel = label(tr("Display name"), "section");
    nameLabel->setBuddy(name_);
    fields->addWidget(nameLabel);
    fields->addWidget(name_);
    auto* roles = new QHBoxLayout;
    auto* roleGroup = new QButtonGroup(form);
    roleJoin_ = button(tr("Join"), "roleButton");
    roleHost_ = button(tr("Host"), "roleButton");
    for (auto* role : {roleHost_, roleJoin_}) {
        role->setCheckable(true);
        roleGroup->addButton(role);
        roles->addWidget(role);
        connect(role, &QPushButton::clicked, this, [this] { address_->setEnabled(local_ || roleJoin_->isChecked()); });
    }
    roleJoin_->setChecked(true);
    fields->addLayout(roles);
    addressLabel_ = label(tr("Server address"), "section");
    address_ = new QLineEdit;
    address_->setObjectName("address");
    addressLabel_->setBuddy(address_);
    fields->addWidget(addressLabel_);
    fields->addWidget(address_);
    port_ = new QSpinBox;
    port_->setAccessibleName(tr("TCP port"));
    port_->setRange(1, 65535);
    port_->setValue(8080);
    port_->setPrefix(tr("TCP port    "));
    fields->addWidget(port_);
    connectionState_ = label(tr("Disconnected"), "statePill");
    fields->addWidget(connectionState_, 0, Qt::AlignLeft);
    formError_ = label("", "error");
    fields->addWidget(formError_);
    fields->addStretch();
    connect_ = button(tr("Connect   →"), "primary");
    connect(connect_, &QPushButton::clicked, this, &MainWindow::openSession);
    connect(name_, &QLineEdit::returnPressed, connect_, &QPushButton::click);
    connect(address_, &QLineEdit::returnPressed, connect_, &QPushButton::click);
    fields->addWidget(connect_, 0, Qt::AlignRight);
    wizard_->addWidget(form);

    auto* waiting = new QWidget;
    auto* pending = new QVBoxLayout(waiting);
    pending->addStretch();
    pending->addWidget(label(tr("Connecting…"), "heading"), 0, Qt::AlignHCenter);
    auto* cancel = button(tr("Cancel"), "soft");
    connect(cancel, &QPushButton::clicked, this, [this] { leaveSession(ExitTarget::Configure); });
    pending->addWidget(cancel, 0, Qt::AlignHCenter);
    pending->addStretch();
    wizard_->addWidget(waiting);
    return page;
}

void MainWindow::chooseMode(bool local) {
    if (local_ != local) address_->clear();
    local_ = local;
}

void MainWindow::configure() {
    addressLabel_->setText(local_ ? tr("Local room name") : tr("Server address or hostname"));
    address_->setPlaceholderText(local_ ? tr("e.g. os-lab") : tr("e.g. 192.168.1.20"));
    if (address_->text().isEmpty()) address_->setText(local_ ? "general" : "127.0.0.1");
    address_->setEnabled(local_ || roleJoin_->isChecked());
    port_->setVisible(!local_);
    formError_->clear();
    wizard_->setCurrentIndex(1);
    steps_->setText(tr("✓   Choose mode\n\n❷   Configure\n\n③   Connect"));
    name_->setFocus();
}

void MainWindow::openSession() {
    formError_->clear();
    connect_->setEnabled(false);
    wizard_->setCurrentIndex(2);
    steps_->setText(tr("✓   Choose mode\n\n✓   Configure\n\n❸   Connect"));
    session_.open(ChatConfig{local_, roleHost_->isChecked(), name_->text().trimmed(),
                             address_->text().trimmed(), static_cast<quint16>(port_->value())});
}

QWidget* MainWindow::makeWorkspace() {
    auto* page = panel("canvas");
    auto* row = new QHBoxLayout(page);
    setMargins(row, 16, 14);
    auto* rail = new QVBoxLayout;
    rail->setSpacing(8);
    rail->addWidget(brand());
    rail->addSpacing(20);
    content_ = new QStackedWidget;
    auto* menu = new QButtonGroup(page);
    const QStringList options{tr("Chats"), tr("Active Users"), tr("System Monitor"), tr("Settings")};
    const QStringList icons{"chats", "users", "monitor", "settings"};
    for (int i = 0; i < options.size(); ++i) {
        auto* item = button(options.at(i), "nav", icons.at(i));
        item->setCheckable(true);
        item->setMinimumWidth(166);
        menu->addButton(item, i);
        rail->addWidget(item);
    }
    menu->button(0)->setChecked(true);
    connect(menu, &QButtonGroup::idClicked, content_, &QStackedWidget::setCurrentIndex);
    connect(&session_, &ChatSession::ready, menu->button(0), &QPushButton::click);
    rail->addStretch();
    modeStatus_ = label("", "status");
    rail->addWidget(modeStatus_);
    account_ = label("", "account");
    rail->addWidget(account_);
    row->addLayout(rail);
    auto* workspace = new QVBoxLayout;
    auto* actions = new QHBoxLayout;
    auto* home = button(tr("Home"), "soft", "home");
    auto* change = button(tr("Switch Mode"), "soft", "switch");
    auto* disconnect = button(tr("Disconnect"), "danger", "disconnect");
    connect(home, &QPushButton::clicked, this, [this] { leaveSession(ExitTarget::Home); });
    connect(change, &QPushButton::clicked, this, [this] { leaveSession(ExitTarget::SwitchMode); });
    connect(disconnect, &QPushButton::clicked, this, [this] { leaveSession(ExitTarget::Configure); });
    actions->addWidget(home);
    actions->addStretch();
    actions->addWidget(change);
    actions->addWidget(disconnect);
    workspace->addLayout(actions);
    workspace->addWidget(content_, 1);
    row->addLayout(workspace, 1);
    content_->addWidget(makeChat());

    auto* users = panel();
    auto* userLayout = new QVBoxLayout(users);
    setMargins(userLayout, 24, 12);
    userLayout->addWidget(label(tr("Active Users"), "heading"));
    userSummary_ = label("", "statePill");
    userLayout->addWidget(userSummary_);
    roster_ = new QListWidget;
    roster_->setSelectionMode(QAbstractItemView::NoSelection);
    roster_->setAccessibleName(tr("Connected members"));
    userLayout->addWidget(roster_, 1);
    content_->addWidget(users);
    content_->addWidget(makeMonitor());
    content_->addWidget(makeSettings());
    return page;
}

QWidget* MainWindow::makeChat() {
    auto* page = new QWidget;
    auto* row = new QHBoxLayout(page);
    setMargins(row, 0, 12);
    auto* chat = panel("chat");
    auto* chatLayout = new QVBoxLayout(chat);
    setMargins(chatLayout, 14, 10);
    auto* header = panel();
    auto* headerLayout = new QHBoxLayout(header);
    setMargins(headerLayout, 9, 10);
    auto* roomIcon = new QLabel;
    roomIcon->setPixmap(syncIcon("logo").pixmap(38, 38));
    headerLayout->addWidget(roomIcon);
    auto* text = new QVBoxLayout;
    text->setSpacing(2);
    text->addWidget(label(tr("General"), "section"));
    roomStatus_ = label("", "muted");
    text->addWidget(roomStatus_);
    headerLayout->addLayout(text, 1);
    auto* exportChat = button(tr("Export chat"), "soft");
    connect(exportChat, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, tr("Export conversation (latest 10000 messages)"), "SyncTalk-chat.txt", tr("Text files (*.txt)"));
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { QMessageBox::warning(this,tr("Export failed"),file.errorString()); return; }
        if (file.write(transcript_.join('\n').toUtf8()) < 0) QMessageBox::warning(this,tr("Export failed"),file.errorString());
    });
    headerLayout->addWidget(exportChat);
    chatLayout->addWidget(header);
    emptyChat_ = label(tr("No messages yet\nSend the first message when the connection is ready."), "emptyChat");
    emptyChat_->setAlignment(Qt::AlignCenter);
    chatLayout->addWidget(emptyChat_, 1);

    scroll_ = new QScrollArea;
    scroll_->setWidgetResizable(true);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* history = new QWidget;
    history->setObjectName("history");
    bubbles_ = new QVBoxLayout(history);
    setMargins(bubbles_, 5, 12);
    bubbles_->addStretch();
    scroll_->setWidget(history);
    chatLayout->addWidget(scroll_, 1);
    sendError_ = label("", "error");
    auto* feedback = new QHBoxLayout;
    feedback->addWidget(sendError_, 1);
    inputCount_ = label("", "muted");
    inputCount_->setObjectName("messageBytes");
    feedback->addWidget(inputCount_, 0, Qt::AlignRight);
    chatLayout->addLayout(feedback);
    auto* compose = new QHBoxLayout;
    composer_ = new QLineEdit;
    composer_->setObjectName("composer");
    composer_->setPlaceholderText(tr("Type a message…"));
    composer_->setAccessibleName(tr("Message"));
    send_ = button(tr("Send"), "primary", "send");
    send_->setObjectName("sendMessage");
    connect(composer_, &QLineEdit::textChanged, this, &MainWindow::refreshComposer);
    connect(send_, &QPushButton::clicked, this, &MainWindow::sendMessage);
    connect(composer_, &QLineEdit::returnPressed, this, &MainWindow::sendMessage);
    compose->addWidget(composer_, 1);
    compose->addWidget(send_);
    chatLayout->addLayout(compose);
    row->addWidget(chat, 1);
    return page;
}

QWidget* MainWindow::makeMonitor() {
    auto* page = panel("chat");
    auto* column = new QVBoxLayout(page);
    setMargins(column, 18, 12);
    column->addWidget(label(tr("System Monitor"), "heading"));
    column->addWidget(label(tr("Real-time overview of the communication system"), "muted"));
    monitorMode_ = label("", "selectedRoom");
    monitorMode_->setAlignment(Qt::AlignCenter);
    column->addWidget(monitorMode_);
    auto* summary = new QHBoxLayout;
    const QStringList titles{tr("Sent"),tr("Received"),tr("Online"),tr("Pending")};
    for(int i=0;i<4;++i) {
        auto* card = panel("kpi"); auto* layout = new QVBoxLayout(card); setMargins(layout,10,2);
        layout->addWidget(label(titles.at(i),"muted"));
        kpis_[i] = label("0","kpiValue"); layout->addWidget(kpis_[i]); summary->addWidget(card,1);
    }
    column->addLayout(summary);
    sessionInfo_ = label("", "muted"); column->addWidget(sessionInfo_);
    auto* cards = new QHBoxLayout;
    transportStats_ = label("", "metric");
    transportStats_->setObjectName("outgoingRingStats");
    syncStats_ = label("", "metric");
    syncStats_->setObjectName("incomingRingStats");
    outgoingView_ = new RingView(false); incomingView_ = new RingView(true);
    for(int i=0;i<2;++i) {
        auto* card = panel(); auto* layout = new QVBoxLayout(card); setMargins(layout,8,4);
        layout->addWidget(i ? syncStats_ : transportStats_);
        layout->addWidget(i ? incomingView_ : outgoingView_); cards->addWidget(card,1);
    }
    column->addLayout(cards);
    auto* chartRow = new QHBoxLayout;
    auto* flow = panel();
    auto* flowLayout = new QVBoxLayout(flow);
    setMargins(flowLayout, 12, 6);
    flowLayout->addWidget(label(tr("Message Flow"), "section"));
    auto* legend = new QHBoxLayout;
    legend->addWidget(label(tr("●  Sent"), "sentLegend"));
    legend->addWidget(label(tr("●  Received"), "receivedLegend"));
    legend->addStretch();
    flowLayout->addLayout(legend);
    chart_ = new FlowChart;
    chart_->setMinimumHeight(102);
    flowLayout->addWidget(chart_, 1);
    chartRow->addWidget(flow, 3);
    totals_ = label("", "metric");
    totals_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    totals_->setMinimumWidth(140);
    chartRow->addWidget(totals_, 1);
    column->addLayout(chartRow, 1);
    return page;
}

QWidget* MainWindow::makeSettings() {
    auto* page = panel();
    auto* column = new QVBoxLayout(page);
    setMargins(column, 24, 14);
    column->addWidget(label(tr("Settings"), "heading"));
    auto* preferences = panel("preference");
    auto* form = new QVBoxLayout(preferences);
    setMargins(form, 16, 10);
    form->addWidget(label(tr("Conversation display"), "section"));
    timestamps_ = new QCheckBox(tr("Show timestamps on new messages"));
    timestamps_->setChecked(QSettings().value("timestamps", true).toBool());
    connect(timestamps_, &QCheckBox::toggled, this, [](bool on) { QSettings().setValue("timestamps", on); });
    form->addWidget(timestamps_);
    auto* dark = new QCheckBox(tr("Dark appearance"));
    dark->setChecked(QSettings().value("dark", false).toBool());
    connect(dark, &QCheckBox::toggled, this, [](bool enabled) {
        QSettings().setValue("dark", enabled);
        QFile base(":/synctalk.qss");
        QFile extra(":/dark.qss");
        if (base.open(QIODevice::ReadOnly)) {
            auto css = base.readAll();
            if (enabled && extra.open(QIODevice::ReadOnly)) css += extra.readAll();
            qApp->setStyleSheet(QString::fromUtf8(css));
        }
    });
    form->addWidget(dark);
    column->addWidget(preferences);
    auto* about = panel(); auto* aboutLayout = new QVBoxLayout(about); setMargins(aboutLayout,16,8);
    aboutLayout->addWidget(label(tr("About SyncTalk"),"section"));
    aboutLayout->addWidget(label(tr("Operating Systems laboratory · C++17 / Qt 6\nTCP sockets and worker thread · Shared memory and counting semaphores"),"muted"));
    auto* reset = button(tr("Reset appearance preferences"),"soft");
    connect(reset,&QPushButton::clicked,this,[this,dark]{timestamps_->setChecked(true);dark->setChecked(false);});
    aboutLayout->addWidget(reset,0,Qt::AlignLeft); column->addWidget(about);
    column->addStretch();
    return page;
}

void MainWindow::beginWorkspace() {
    const auto& config = session_.config();
    QSettings().setValue("name", config.name);
    while (bubbles_->count() > 1) {
        auto* item = bubbles_->takeAt(0);
        delete item->widget();
        delete item;
    }
    composer_->clear();
    sendError_->clear();
    emptyChat_->show();
    scroll_->hide();
    sent_ = received_ = 0;
    transcript_.clear(); elapsed_.start();
    chart_->reset();
    account_->setText(config.name);
    monitorMode_->setText(config.local ? tr("Local Chat (IPC)") : tr("Network Chat (TCP)"));
    refreshRoster();
    refreshMonitor();
    statsTimer_.start(2000);
    pages_->setCurrentIndex(2);
    composer_->setFocus();
}

void MainWindow::refreshRoster() {
    const auto users = session_.members();
    const bool awaitingPeer = session_.active() && !session_.connected() && session_.config().local;
    const auto mode = session_.config().local ? tr("Local Mode") : tr("Network Mode");
    const auto state = session_.statusText();
    modeStatus_->setText(mode + '\n' + state);
    const int peerCount = session_.connected() ? static_cast<int>(users.size()) : 0;
    const auto count = peerCount == 1 ? tr("1 member") : tr("%1 members").arg(peerCount);
    roomStatus_->setText(awaitingPeer ? tr("Waiting for peer · Local Chat") : count + " · " + state);
    userSummary_->setText(awaitingPeer ? tr("Waiting for peer · Your room is ready")
        : (peerCount ? count + " · " + state : tr("No users connected")));
    roster_->clear();
    if (session_.active()) {
        for (int i = 0; i < users.size(); ++i) {
            const auto& name = users.at(i);
            auto* entry = new QListWidgetItem(roster_);
            entry->setSizeHint(QSize(150, 62));
            auto* card = new QWidget;
            auto* row = new QHBoxLayout(card);
            setMargins(row, 6, 11);
            row->addWidget(avatar(name.left(1).toUpper()));
            auto* details = new QVBoxLayout;
            details->setSpacing(2);
            details->addWidget(label(name, "section"));
            details->addWidget(label(awaitingPeer && i == 0 ? tr("Room ready · waiting") : tr("Online"), "muted"));
            row->addLayout(details, 1);
            roster_->setItemWidget(entry, card);
        }
    }
    refreshComposer();
}

void MainWindow::refreshMonitor() {
    const auto cfg = session_.config();
    outgoingView_->setVisible(cfg.local); incomingView_->setVisible(cfg.local);
    const int values[]{sent_,received_,session_.connected()?static_cast<int>(session_.members().size()):0,session_.pendingCount()};
    for(int i=0;i<4;++i) kpis_[i]->setText(QString::number(values[i]));
    const auto seconds = elapsed_.isValid()?elapsed_.elapsed()/1000:0;
    sessionInfo_->setText(tr("Session: %1 min %2 sec  ·  %3").arg(seconds/60).arg(seconds%60).arg(session_.statusText()));
    if (cfg.local) {
        const auto showRing = [this](QLabel* target, const QString& direction, const std::optional<RingSnapshot>& snapshot) {
            if (!snapshot) { target->setText(direction + tr(" · snapshot unavailable")); return; }
            target->setText(direction + tr("\nHead: %1 · Tail: %2\n%3 used / %4 slots\nPeak: %5 / %4 · Writes: %6\nEmpty: %7 · Full: %3")
                .arg(snapshot->head).arg(snapshot->tail).arg(snapshot->used).arg(MAX_MESSAGES)
                .arg(snapshot->peak).arg(snapshot->produced).arg(MAX_MESSAGES - snapshot->used));
        };
        const auto out = session_.ring(), in = session_.incomingRing();
        showRing(transportStats_, tr("Outgoing ring"), out);
        showRing(syncStats_, tr("Incoming ring"), in);
        outgoingView_->setSnapshot(out); incomingView_->setSnapshot(in);
    } else {
        transportStats_->setText(tr("TCP Socket\n%1:%2").arg(cfg.host ? "127.0.0.1" : cfg.address).arg(cfg.port));
        syncStats_->setText(cfg.host ? tr("Server worker: %1\n%2 socket(s) · %3 frame(s) routed")
                                            .arg(session_.workerRunning() ? tr("Running") : tr("Stopped"))
                                            .arg(session_.peers()).arg(session_.forwarded())
                                      : tr("Client socket connected\n%1 registered member(s)").arg(session_.members().size()));
    }
    totals_->setText(tr("Statistics\nTotal messages  %1\nSent  %2\nReceived  %3\nOnline  %4\n%5\nPending  %6\nSent = submitted, not delivery confirmed")
                         .arg(sent_ + received_).arg(sent_).arg(received_)
                         .arg(session_.connected() ? session_.members().size() : 0).arg(session_.statusText()).arg(session_.pendingCount()));
    chart_->sample(sent_, received_);
}

void MainWindow::addMessage(const QString& sender, const QString& text, bool own) {
    transcript_.append(QDateTime::currentDateTime().toString(Qt::ISODate)+" | "+sender+" | "+text);
    if (transcript_.size() > 10000) transcript_.removeFirst();
    emptyChat_->hide();
    scroll_->show();
    auto* row = new QWidget;
    auto* rowLayout = new QHBoxLayout(row);
    setMargins(rowLayout, 0, 8);
    auto* detail = new QVBoxLayout;
    detail->setSpacing(4);
    auto caption = sender + (own ? tr(" · Submitted") : QString());
    if (timestamps_->isChecked()) caption += "    " + QTime::currentTime().toString("hh:mm");
    detail->addWidget(label(caption, "muted"), 0, own ? Qt::AlignRight : Qt::AlignLeft);
    auto* message = label(text, own ? "ownBubble" : "bubble");
    message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    message->setFixedWidth(qBound(85, QFontMetrics(message->font()).horizontalAdvance(text) + 34, 365));
    detail->addWidget(message, 0, own ? Qt::AlignRight : Qt::AlignLeft);
    if (own) rowLayout->addStretch();
    else rowLayout->addWidget(avatar(sender.left(1).toUpper()), 0, Qt::AlignTop);
    rowLayout->addLayout(detail);
    if (own) rowLayout->addWidget(avatar(sender.left(1).toUpper()), 0, Qt::AlignTop);
    else rowLayout->addStretch();
    bubbles_->insertWidget(bubbles_->count() - 1, row);
    if (bubbles_->count() > 501) {
        auto* first = bubbles_->takeAt(0);
        delete first->widget();
        delete first;
    }
    QTimer::singleShot(0, scroll_, [this] {
        scroll_->verticalScrollBar()->setValue(scroll_->verticalScrollBar()->maximum());
    });
}

void MainWindow::sendMessage() {
    if (!send_->isEnabled()) return;
    const auto body = composer_->text();
    const auto failure = session_.send(body);
    sendError_->setText(failure);
    if (!failure.isEmpty()) return;
    composer_->clear();
    if (session_.pendingCount()) sendError_->setText(tr("Pending: %1 message(s), retrying automatically.").arg(session_.pendingCount()));
}


void MainWindow::refreshComposer() {
    const auto text = composer_->text();
    const auto bytes = text.toUtf8().size();
    inputCount_->setText(tr("%1 / 255 UTF-8 bytes").arg(bytes));
    const bool oversized = bytes >= TEXT_SIZE;
    send_->setEnabled(session_.connected() && !text.trimmed().isEmpty() && !oversized);
    sendError_->setText(oversized ? tr("Message is too long. 255 UTF-8 bytes maximum.") : QString());
}

bool MainWindow::confirmLeave() {
    return !session_.active()
        || QMessageBox::question(this, tr("Leave conversation?"),
            tr("This will close the current connection. %1 pending message(s) will be discarded. Continue?").arg(session_.pendingCount()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void MainWindow::leaveSession(ExitTarget target) {
    if (!confirmLeave()) return;
    session_.close();
    statsTimer_.stop();
    connect_->setEnabled(true);
    connectionState_->setText(session_.statusText());
    if (target == ExitTarget::SwitchMode) {
        auto* other = local_ ? networkCard_ : localCard_;
        other->click();
    }
    if (target == ExitTarget::Configure) configure();
    else {
        wizard_->setCurrentIndex(0);
        steps_->setText(tr("❶   Choose mode\n\n②   Configure\n\n③   Connect"));
    }
    pages_->setCurrentIndex(target == ExitTarget::Home ? 0 : 1);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!confirmLeave()) {
        event->ignore();
        return;
    }
    session_.close();
    event->accept();
}

MainWindow::~MainWindow() {
    session_.disconnect(this);
    session_.close();
}
