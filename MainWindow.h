#pragma once
#include "ChatSession.h"
#include <QWidget>
#include <QElapsedTimer>
#include <QStringList>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QStackedWidget;
class QVBoxLayout;
class FlowChart;
class RingView;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* makeWelcome();
    QWidget* makeWizard();
    QWidget* makeWorkspace();
    QWidget* makeChat();
    QWidget* makeMonitor();
    QWidget* makeSettings();
    void chooseMode(bool local);
    void configure();
    void openSession();
    void beginWorkspace();
    void addMessage(const QString& sender, const QString& text, bool own);
    void refreshRoster();
    void refreshMonitor();
    void sendMessage();
    void refreshComposer();
    bool confirmLeave();
    enum class ExitTarget { Home, Configure, SwitchMode };
    void leaveSession(ExitTarget target);

    ChatSession session_;
    QStackedWidget* pages_ = nullptr;
    QStackedWidget* wizard_ = nullptr;
    QStackedWidget* content_ = nullptr;
    QPushButton* networkCard_ = nullptr;
    QPushButton* localCard_ = nullptr;
    QPushButton* roleHost_ = nullptr;
    QPushButton* roleJoin_ = nullptr;
    QPushButton* connect_ = nullptr;
    QPushButton* send_ = nullptr;
    QLabel* addressLabel_ = nullptr;
    QLabel* formError_ = nullptr;
    QLabel* steps_ = nullptr;
    QLabel* modeStatus_ = nullptr;
    QLabel* account_ = nullptr;
    QLabel* roomStatus_ = nullptr;
    QLabel* monitorMode_ = nullptr;
    QLabel* transportStats_ = nullptr;
    QLabel* syncStats_ = nullptr;
    QLabel* totals_ = nullptr;
    QLabel* inputCount_ = nullptr;
    QLabel* emptyChat_ = nullptr;
    QLabel* userSummary_ = nullptr;
    QLabel* connectionState_ = nullptr;
    QLabel* sendError_ = nullptr;
    QLineEdit* name_ = nullptr;
    QLineEdit* address_ = nullptr;
    QLineEdit* composer_ = nullptr;
    QSpinBox* port_ = nullptr;
    QCheckBox* timestamps_ = nullptr;
    QListWidget* roster_ = nullptr;
    QScrollArea* scroll_ = nullptr;
    QVBoxLayout* bubbles_ = nullptr;
    FlowChart* chart_ = nullptr;
    RingView* outgoingView_ = nullptr;
    RingView* incomingView_ = nullptr;
    QLabel* kpis_[4]{};
    QLabel* sessionInfo_ = nullptr;
    QElapsedTimer elapsed_;
    QStringList transcript_;
    QTimer statsTimer_;
    bool local_ = false;
    int sent_ = 0;
    int received_ = 0;
};
