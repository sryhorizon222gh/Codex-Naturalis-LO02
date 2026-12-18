#pragma once

#include "core/cards.hpp"
#include "core/board.hpp"
#include "lan/lan.hpp"
#include <QTimer>
#include <QWidget>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class BoardView;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTextBrowser;
class ScoreBoardWidget;
namespace ui { class ConfettiOverlay; }

class OnlinePage final : public QWidget {
public:
    explicit OnlinePage(QWidget* parent = nullptr);
    ~OnlinePage() override;

    void shutdown();
    bool allowClose();
    void escape();
    std::function<void()> onBackHome;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;

    canopy::lan::HubServer localServer_;
    canopy::lan::HubClient client_;
    QTimer pollTimer_;
    QTimer pingTimer_;

    QStackedWidget* stack_ = nullptr;

    // Connect page
    QLineEdit *nickEdit_ = nullptr, *hostEdit_ = nullptr;
    QSpinBox *portSpin_ = nullptr, *serverPortSpin_ = nullptr;
    QLabel *connStatus_ = nullptr, *serverStatus_ = nullptr, *connIcon_ = nullptr;
    QPushButton *connectBtn_ = nullptr, *serverToggleBtn_ = nullptr, *copyIpBtn_ = nullptr;

    // Lobby page
    QLabel *lobbyUser_ = nullptr, *roomHeader_ = nullptr, *roomPlayers_ = nullptr;
    QListWidget* roomList_ = nullptr;
    QLineEdit* roomTitleEdit_ = nullptr;
    QComboBox* roomCountCombo_ = nullptr;
    QPushButton *joinBtn_ = nullptr, *startBtn_ = nullptr, *leaveRoomBtn_ = nullptr;
    QWidget* waitingPanel_ = nullptr;
    std::array<QPushButton*, 4> waitColors_{};
    QTextBrowser* lobbyChat_ = nullptr;
    QLineEdit* lobbyChatInput_ = nullptr;

    // Match page
    QLabel *matchStatus_ = nullptr, *matchHint_ = nullptr, *matchRes_ = nullptr, *matchGoalInfo_ = nullptr;
    QLabel *matchCampTitle_ = nullptr, *matchResultTitle_ = nullptr, *matchResultDetail_ = nullptr;
    QStackedWidget* matchBody_ = nullptr;
    QWidget *setupPane_ = nullptr, *playPane_ = nullptr, *resultPane_ = nullptr;
    std::array<QPushButton*, 2> setupCamps_{}, setupOffers_{};
    QPushButton* setupConfirm_ = nullptr;
    QLabel *setupGoalsLabel_ = nullptr;
    std::array<QLabel*, 3> setupHandLabels_{};
    int setupCampChoice_ = -1, setupGoalChoice_ = -1;
    bool setupLocked_ = false;

    BoardView* board_ = nullptr;
    ScoreBoardWidget* scoreBoard_ = nullptr;
    ui::ConfettiOverlay* confetti_ = nullptr;
    std::array<QPushButton*, 4> seatTabs_{};
    std::array<QPushButton*, 3> handBtns_{};
    std::array<QPushButton*, 6> marketBtns_{};
    std::array<QLabel*, 7> resIcons_{}, resCounts_{};
    QPushButton *flipBtn_ = nullptr, *restBtn_ = nullptr, *skipOfflineBtn_ = nullptr, *chatToggleBtn_ = nullptr;
    QWidget* matchChatDrawer_ = nullptr;
    QTextBrowser* matchChat_ = nullptr;
    QLineEdit* matchChatInput_ = nullptr;
    int unreadChat_ = 0;

    int selectedHand_ = -1;
    canopy::Side selectedSide_ = canopy::Side::Front;
    std::size_t viewedSeat_ = 0;
    std::string myName_;
    int myRoomId_ = 0;

    void buildConnectPage();
    void buildLobbyPage();
    void buildMatchPage();

    void toggleLocalServer();
    void connectToHub();
    void disconnectFromHub(const QString& reason = {});
    void pollNetwork();
    void handleMessage(const std::string& raw);
    void appendChat(const QString& time, const QString& sender, const QString& text, bool system, const QString& scope);
    void sendChat(QLineEdit* input);
    void refreshMatchUi(bool resetView, bool animateNewest);
    void selectHand(int idx, canopy::Side side);
    void updateSetupVisibility(bool reveal);
    void switchBoardView(std::size_t seat, bool reset);
    void sendJson(const std::string& dumped);
};
