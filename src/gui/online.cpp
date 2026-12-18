#include "online.hpp"
#include "assets.hpp"
#include "boardview.hpp"
#include "cardart.hpp"
#include "effects.hpp"
#include "scoreboard.hpp"
#include "settings.hpp"
#include "core/scoring.hpp"
#include <nlohmann/json.hpp>

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>
#include <map>

using namespace canopy;
using Json = nlohmann::json;

namespace {
constexpr std::array<const char*, 6> kSourceKeys{
    "FieldA", "FieldB", "FieldDeck", "SurveyA", "SurveyB", "SurveyDeck"
};
const char* kColorNames[]{"红", "蓝", "绿", "黄"};

QString qs(const std::string& s) { return QString::fromStdString(s); }

QPixmap goalPix(const Goal& g)
{
    QPixmap pix(600, 380);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    art::drawGoal(p, pix.rect(), g);
    return pix;
}

BoardView::Options computeLocalPreviews(const Catalog& cat, const Json& tilesJson,
                                        CardId cardId, Side side, bool& lacksResources)
{
    lacksResources = false;
    if (tilesJson.empty()) return {};
    Board board;
    board.start(cat, tilesJson.at(0).at("cardId").get<CardId>(),
                tilesJson.at(0).at("side") == "front" ? Side::Front : Side::Back);
    // Reconstruct placed cards in chronological order directly onto Board.
    for (std::size_t i = 1; i < tilesJson.size(); ++i) {
        const auto& t = tilesJson.at(i);
        board.place(cat, t.at("cardId").get<CardId>(),
                    t.at("side") == "front" ? Side::Front : Side::Back,
                    {t.at("x").get<int>(), t.at("y").get<int>()});
    }
    auto opts = board.previews(cat, cardId, side);
    if (opts.empty() && side == Side::Front) {
        const auto& card = cat.at(cardId);
        const auto& f = card.face(side);
        const auto cur = board.visible(cat);
        lacksResources = false;
        for (int k = 0; k < 4; ++k) lacksResources |= cur[k] < f.cost[k];
    }
    return opts;
}
}  // namespace

struct OnlinePage::Impl {
    Catalog base = baseCatalog();
    Json rooms = Json::array();
    Json room;
    Json state;
    int lastRevision = 0;
    std::size_t lastMyTileCount = 0;

    const Catalog& catalog() const { return base; }
    const std::vector<Goal>& objectives() const { return baseGoals(); }
};

OnlinePage::OnlinePage(QWidget* parent)
    : QWidget(parent), impl_(std::make_unique<Impl>())
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    stack_ = new QStackedWidget;
    root->addWidget(stack_);

    buildConnectPage();
    buildLobbyPage();
    buildMatchPage();

    pollTimer_.setInterval(40);
    connect(&pollTimer_, &QTimer::timeout, this, &OnlinePage::pollNetwork);
    pingTimer_.setInterval(12000);
    connect(&pingTimer_, &QTimer::timeout, this, [this] {
        if (client_.isConnected()) client_.sendPing();
    });
}

OnlinePage::~OnlinePage()
{
    shutdown();
}

void OnlinePage::shutdown()
{
    pollTimer_.stop();
    pingTimer_.stop();
    client_.disconnect();
    localServer_.stop();
}

bool OnlinePage::allowClose()
{
    if (stack_->currentWidget() == stack_->widget(2) && impl_->state.is_object() &&
        impl_->state.value("phase", "") != "finished") {
        auto ans = QMessageBox::question(this, "离开联机对局？",
            "离开后你的座位会保留，稍后可用相同昵称点击重连返回。确定离开吗？",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ans != QMessageBox::Yes) return false;
    }
    return true;
}

void OnlinePage::escape()
{
    if (stack_->currentIndex() == 2) {
        if (selectedHand_ >= 0) {
            selectHand(-1, Side::Front);
            return;
        }
        if (!allowClose()) return;
        sendJson(Json{{"type", "leave_room"}}.dump());
        stack_->setCurrentIndex(1);
        return;
    }
    if (stack_->currentIndex() == 1) {
        if (myRoomId_ != 0) {
            sendJson(Json{{"type", "leave_room"}}.dump());
            return;
        }
        disconnectFromHub();
        return;
    }
    if (onBackHome) onBackHome();
}

void OnlinePage::buildConnectPage()
{
    auto* page = new QWidget;
    stack_->addWidget(page);
    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(60, 28, 60, 28);
    outer->addStretch();

    auto* row = new QHBoxLayout;
    row->setSpacing(24);
    outer->addLayout(row);

    // Join card
    auto* joinCard = new QWidget;
    joinCard->setStyleSheet("QWidget#card { background:#fffaf0; border:2px solid #c6aa70; border-radius:12px; }");
    joinCard->setObjectName("card");
    auto* jb = new QVBoxLayout(joinCard);
    jb->setContentsMargins(24, 22, 24, 22);
    jb->setSpacing(10);
    auto* jt = new QLabel("加入联机大厅");
    jt->setStyleSheet("font:bold 22px 'Microsoft YaHei UI'; color:#164d40;");
    jb->addWidget(jt);
    auto* jh = new QLabel("支持多房间、官方基础 102 张、对手公开棋盘同步、同昵称断线重连与局内聊天。");
    jh->setWordWrap(true);
    jh->setStyleSheet("font-size:13px; color:#577064;");
    jb->addWidget(jh);
    nickEdit_ = new QLineEdit;
    nickEdit_->setPlaceholderText("输入昵称（全局唯一，掉线重连用同名）");
    nickEdit_->setMaxLength(24);
    jb->addWidget(nickEdit_);
    auto* addrRow = new QHBoxLayout;
    hostEdit_ = new QLineEdit("127.0.0.1");
    hostEdit_->setPlaceholderText("服务器 IP 或主机名");
    portSpin_ = new QSpinBox;
    portSpin_->setRange(1, 65535);
    portSpin_->setValue(lan::defaultHubPort);
    addrRow->addWidget(hostEdit_, 1);
    addrRow->addWidget(portSpin_);
    jb->addLayout(addrRow);
    connectBtn_ = new QPushButton("连接大厅   →");
    connectBtn_->setObjectName("play");
    connectBtn_->setCursor(Qt::PointingHandCursor);
    connect(connectBtn_, &QPushButton::clicked, this, &OnlinePage::connectToHub);
    connect(nickEdit_, &QLineEdit::returnPressed, this, &OnlinePage::connectToHub);
    jb->addWidget(connectBtn_);
    auto* stRow = new QHBoxLayout;
    connIcon_ = new QLabel;
    connIcon_->setFixedSize(18, 18);
    connStatus_ = new QLabel;
    connStatus_->setStyleSheet("font-size:13px; color:#785129;");
    connStatus_->setWordWrap(true);
    stRow->addWidget(connIcon_);
    stRow->addWidget(connStatus_, 1);
    jb->addLayout(stRow);
    row->addWidget(joinCard, 1);

    // Embedded server card
    auto* srvCard = new QWidget;
    srvCard->setObjectName("card");
    srvCard->setStyleSheet("QWidget#card { background:#f3ead2; border:2px solid #b89b60; border-radius:12px; }");
    auto* sb = new QVBoxLayout(srvCard);
    sb->setContentsMargins(24, 22, 24, 22);
    sb->setSpacing(10);
    auto* st = new QLabel("内置本地大厅服务器");
    st->setStyleSheet("font:bold 20px 'Microsoft YaHei UI'; color:#164d40;");
    sb->addWidget(st);
    auto* sh = new QLabel("房主无需另开命令行，直接在此启动局域网多房间服务器，再把本机 IP 发给朋友。");
    sh->setWordWrap(true);
    sh->setStyleSheet("font-size:13px; color:#577064;");
    sb->addWidget(sh);
    auto* spRow = new QHBoxLayout;
    spRow->addWidget(new QLabel("监听端口："));
    serverPortSpin_ = new QSpinBox;
    serverPortSpin_->setRange(1024, 65535);
    serverPortSpin_->setValue(lan::defaultHubPort);
    spRow->addWidget(serverPortSpin_);
    sb->addLayout(spRow);
    serverToggleBtn_ = new QPushButton("启动本地服务器");
    serverToggleBtn_->setCursor(Qt::PointingHandCursor);
    connect(serverToggleBtn_, &QPushButton::clicked, this, &OnlinePage::toggleLocalServer);
    sb->addWidget(serverToggleBtn_);
    copyIpBtn_ = new QPushButton("复制本机局域网 IP");
    copyIpBtn_->setCursor(Qt::PointingHandCursor);
    if (auto pix = art::iconPixmap("copyIcon.png"); !pix.isNull()) {
        copyIpBtn_->setIcon(QIcon(pix)); copyIpBtn_->setIconSize({16, 16});
    }
    connect(copyIpBtn_, &QPushButton::clicked, this, [this] {
        const QString ip = qs(lan::localIpv4Hint());
        const QString full = localServer_.isRunning() ? QString("%1:%2").arg(ip).arg(localServer_.port()) : ip;
        if (auto* cb = QApplication::clipboard()) cb->setText(full);
        serverStatus_->setText("已复制到剪贴板：" + full);
    });
    sb->addWidget(copyIpBtn_);
    serverStatus_ = new QLabel("当前状态：未启动");
    serverStatus_->setWordWrap(true);
    serverStatus_->setStyleSheet("font-size:13px; color:#577064;");
    sb->addWidget(serverStatus_);
    sb->addStretch();
    row->addWidget(srvCard, 1);

    outer->addSpacing(16);
    auto* back = new QPushButton("←   返回主菜单");
    back->setObjectName("back");
    back->setCursor(Qt::PointingHandCursor);
    connect(back, &QPushButton::clicked, this, [this] { if (onBackHome) onBackHome(); });
    outer->addWidget(back, 0, Qt::AlignLeft);
    outer->addStretch();
}

void OnlinePage::buildLobbyPage()
{
    auto* page = new QWidget;
    stack_->addWidget(page);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(10);

    auto* top = new QHBoxLayout;
    lobbyUser_ = new QLabel("已连接大厅");
    lobbyUser_->setStyleSheet("font:bold 18px 'Microsoft YaHei UI'; color:#164d40;");
    top->addWidget(lobbyUser_, 1);
    auto* refresh = new QPushButton("刷新列表");
    refresh->setCursor(Qt::PointingHandCursor);
    if (auto pix = art::iconPixmap("refreshIcon.png"); !pix.isNull()) {
        refresh->setIcon(QIcon(pix)); refresh->setIconSize({16, 16});
    }
    connect(refresh, &QPushButton::clicked, this, [this] { sendJson(R"({"type":"list_rooms"})"); });
    top->addWidget(refresh);
    auto* disc = new QPushButton("断开连接");
    disc->setCursor(Qt::PointingHandCursor);
    connect(disc, &QPushButton::clicked, this, [this] { disconnectFromHub("已主动断开连接。"); });
    top->addWidget(disc);
    root->addLayout(top);

    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    root->addLayout(body, 1);

    // Left: rooms + create
    auto* left = new QVBoxLayout;
    body->addLayout(left, 3);
    auto* rl = new QLabel("房间列表（掉线对局可点“加入/重连”恢复）");
    rl->setStyleSheet("font-weight:bold; color:#785129;");
    left->addWidget(rl);
    roomList_ = new QListWidget;
    roomList_->setStyleSheet("QListWidget { background:#fffaf0; border:1px solid #cbbd99; border-radius:8px; font-size:14px; }"
                             "QListWidget::item { padding:8px; border-bottom:1px solid #ebe1c8; }"
                             "QListWidget::item:selected { background:#174f40; color:#fff5dc; }");
    left->addWidget(roomList_, 1);

    joinBtn_ = new QPushButton("加入 / 重连选中房间");
    joinBtn_->setObjectName("play");
    joinBtn_->setCursor(Qt::PointingHandCursor);
    connect(joinBtn_, &QPushButton::clicked, this, [this] {
        auto* item = roomList_->currentItem();
        if (!item) return;
        const int rid = item->data(Qt::UserRole).toInt();
        sendJson(Json{{"type", "join_room"}, {"roomId", rid}}.dump());
    });
    connect(roomList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (!item) return;
        sendJson(Json{{"type", "join_room"}, {"roomId", item->data(Qt::UserRole).toInt()}}.dump());
    });
    left->addWidget(joinBtn_);

    auto* createBox = new QGridLayout;
    roomTitleEdit_ = new QLineEdit;
    roomTitleEdit_->setPlaceholderText("房间名（可选）");
    roomCountCombo_ = new QComboBox;
    roomCountCombo_->addItems({"2 人", "3 人", "4 人"});
    auto* createBtn = new QPushButton("创建房间");
    createBtn->setObjectName("play");
    createBtn->setCursor(Qt::PointingHandCursor);
    connect(createBtn, &QPushButton::clicked, this, [this] {
        sendJson(Json{
            {"type", "create_room"},
            {"title", roomTitleEdit_->text().trimmed().toStdString()},
            {"target", roomCountCombo_->currentIndex() + 2},
            {"deck", "base"},
            {"mode", "classic"}
        }.dump());
    });
    createBox->addWidget(roomTitleEdit_, 0, 0, 1, 2);
    createBox->addWidget(roomCountCombo_, 0, 2);
    auto* deckHint = new QLabel("官方基础 102 张 · 20 分收尾");
    deckHint->setStyleSheet("font-size:12px; color:#577064;");
    createBox->addWidget(deckHint, 1, 0, 1, 2);
    createBox->addWidget(createBtn, 1, 2);
    left->addLayout(createBox);

    // Waiting room panel (hidden when not in a room)
    waitingPanel_ = new QWidget;
    waitingPanel_->setObjectName("wait");
    waitingPanel_->setStyleSheet("QWidget#wait { background:#efe5ca; border:2px solid #c6aa70; border-radius:10px; }");
    auto* wb = new QVBoxLayout(waitingPanel_);
    wb->setContentsMargins(14, 12, 14, 12);
    roomHeader_ = new QLabel;
    roomHeader_->setStyleSheet("font:bold 17px 'Microsoft YaHei UI'; color:#164d40;");
    roomHeader_->setWordWrap(true);
    wb->addWidget(roomHeader_);
    roomPlayers_ = new QLabel;
    roomPlayers_->setWordWrap(true);
    roomPlayers_->setStyleSheet("font-size:14px;");
    wb->addWidget(roomPlayers_);
    auto* cr = new QHBoxLayout;
    for (int i = 0; i < 4; ++i) {
        auto* cb = waitColors_[i] = new QPushButton(kColorNames[i]);
        cb->setCheckable(true);
        cb->setCursor(Qt::PointingHandCursor);
        if (auto tok = art::tokenPixmap(i); !tok.isNull()) {
            cb->setIcon(QIcon(tok)); cb->setIconSize({18, 18});
        }
        connect(cb, &QPushButton::clicked, this, [this, i] {
            sendJson(Json{{"type", "set_color"}, {"color", i}}.dump());
        });
        cr->addWidget(cb);
    }
    wb->addLayout(cr);
    wb->addStretch();
    startBtn_ = new QPushButton("开始对局   →");
    startBtn_->setObjectName("play");
    startBtn_->setCursor(Qt::PointingHandCursor);
    connect(startBtn_, &QPushButton::clicked, this, [this] { sendJson(R"({"type":"start"})"); });
    wb->addWidget(startBtn_);
    leaveRoomBtn_ = new QPushButton("离开房间");
    leaveRoomBtn_->setCursor(Qt::PointingHandCursor);
    connect(leaveRoomBtn_, &QPushButton::clicked, this, [this] { sendJson(R"({"type":"leave_room"})"); });
    wb->addWidget(leaveRoomBtn_);
    waitingPanel_->hide();
    body->addWidget(waitingPanel_, 2);

    // Right: chat
    auto* right = new QVBoxLayout;
    body->addLayout(right, 2);
    auto* cl = new QLabel("大厅 / 房间聊天");
    cl->setStyleSheet("font-weight:bold; color:#785129;");
    right->addWidget(cl);
    lobbyChat_ = new QTextBrowser;
    lobbyChat_->setStyleSheet("QTextBrowser { background:#fffaf0; border:1px solid #cbbd99; border-radius:8px; font-size:13px; }");
    right->addWidget(lobbyChat_, 1);
    auto* ci = new QHBoxLayout;
    lobbyChatInput_ = new QLineEdit;
    lobbyChatInput_->setPlaceholderText("输入消息，回车发送...");
    lobbyChatInput_->setMaxLength(200);
    auto* sendBtn = new QPushButton("发送");
    sendBtn->setCursor(Qt::PointingHandCursor);
    connect(sendBtn, &QPushButton::clicked, this, [this] { sendChat(lobbyChatInput_); });
    connect(lobbyChatInput_, &QLineEdit::returnPressed, this, [this] { sendChat(lobbyChatInput_); });
    ci->addWidget(lobbyChatInput_, 1);
    ci->addWidget(sendBtn);
    right->addLayout(ci);
}

void OnlinePage::buildMatchPage()
{
    auto* page = new QWidget;
    stack_->addWidget(page);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);

    auto* top = new QHBoxLayout;
    top->setSpacing(5);
    auto* leave = new QPushButton("离开房间");
    leave->setCursor(Qt::PointingHandCursor);
    connect(leave, &QPushButton::clicked, this, [this] {
        if (!allowClose()) return;
        sendJson(R"({"type":"leave_room"})");
        stack_->setCurrentIndex(1);
    });
    top->addWidget(leave);
    matchStatus_ = new QLabel;
    matchStatus_->setAlignment(Qt::AlignCenter);
    matchStatus_->setStyleSheet("font:bold 15px 'Microsoft YaHei UI'; color:#164d40;");
    top->addWidget(matchStatus_, 1);
    skipOfflineBtn_ = new QPushButton("跳过掉线回合");
    skipOfflineBtn_->setVisible(false);
    connect(skipOfflineBtn_, &QPushButton::clicked, this, [this] { sendJson(R"({"type":"skip_offline"})"); });
    top->addWidget(skipOfflineBtn_);
    auto* fit = new QPushButton("适应全局");
    top->addWidget(fit);
    chatToggleBtn_ = new QPushButton("聊天");
    chatToggleBtn_->setCheckable(true);
    chatToggleBtn_->setChecked(true);
    connect(chatToggleBtn_, &QPushButton::clicked, this, [this](bool on) {
        matchChatDrawer_->setVisible(on);
        if (on) { unreadChat_ = 0; chatToggleBtn_->setText("聊天"); }
    });
    top->addWidget(chatToggleBtn_);
    root->addLayout(top);

    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(4);
    for (int i = 0; i < 4; ++i) {
        auto* b = seatTabs_[i] = new QPushButton;
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setVisible(false);
        b->setStyleSheet("QPushButton { font-size:13px; padding:3px 10px; min-height:26px; }"
                         "QPushButton:checked { background:#174f40; color:#fff5dc; }");
        connect(b, &QPushButton::clicked, this, [this, i] { switchBoardView(i, true); });
        tabRow->addWidget(b);
    }
    tabRow->addStretch();
    root->addLayout(tabRow);

    matchBody_ = new QStackedWidget;
    root->addWidget(matchBody_, 1);

    // 0: Setup pane
    setupPane_ = new QWidget;
    matchBody_->addWidget(setupPane_);
    auto* sb = new QVBoxLayout(setupPane_);
    sb->addStretch();
    matchCampTitle_ = new QLabel("开局准备");
    matchCampTitle_->setAlignment(Qt::AlignCenter);
    matchCampTitle_->setStyleSheet("font:bold 20px 'Microsoft YaHei UI'; color:#164d40;");
    sb->addWidget(matchCampTitle_);
    setupGoalsLabel_ = new QLabel;
    setupGoalsLabel_->setAlignment(Qt::AlignCenter);
    sb->addWidget(setupGoalsLabel_);
    auto* cRow = new QHBoxLayout;
    auto* cGrp = new QButtonGroup(setupPane_);
    cRow->addStretch();
    for (int i = 0; i < 2; ++i) {
        auto* b = setupCamps_[i] = new QPushButton;
        b->setCheckable(true);
        b->setIconSize({220, 140});
        b->setStyleSheet("QPushButton { min-height:146px; border:3px solid #d5c6a3; } QPushButton:checked { border-color:#b47822; background:#ffdc86; }");
        cGrp->addButton(b, i);
        cRow->addWidget(b);
    }
    cRow->addStretch();
    sb->addLayout(cRow);
    auto* oRow = new QHBoxLayout;
    auto* oGrp = new QButtonGroup(setupPane_);
    oRow->addStretch();
    for (int i = 0; i < 2; ++i) {
        auto* b = setupOffers_[i] = new QPushButton;
        b->setCheckable(true);
        b->setIconSize({220, 140});
        b->setStyleSheet("QPushButton { min-height:146px; border:3px solid #d5c6a3; } QPushButton:checked { border-color:#b47822; background:#ffdc86; }");
        oGrp->addButton(b, i);
        oRow->addWidget(b);
    }
    oRow->addStretch();
    sb->addLayout(oRow);
    auto* hRow = new QHBoxLayout;
    hRow->addStretch();
    for (int i = 0; i < 3; ++i) {
        setupHandLabels_[i] = new QLabel;
        hRow->addWidget(setupHandLabels_[i]);
    }
    hRow->addStretch();
    sb->addLayout(hRow);
    connect(cGrp, &QButtonGroup::idClicked, this, [this](int i) {
        setupCampChoice_ = i;
        setupConfirm_->setEnabled(setupCampChoice_ >= 0 && (setupGoalChoice_ >= 0 || !setupLocked_));
    });
    connect(oGrp, &QButtonGroup::idClicked, this, [this](int i) {
        setupGoalChoice_ = i;
        setupConfirm_->setEnabled(setupCampChoice_ >= 0 && setupGoalChoice_ >= 0);
    });
    setupConfirm_ = new QPushButton("确认开局选择");
    setupConfirm_->setObjectName("play");
    setupConfirm_->setEnabled(false);
    connect(setupConfirm_, &QPushButton::clicked, this, [this] {
        if (!setupLocked_ && setupCampChoice_ >= 0) {
            setupLocked_ = true;
            updateSetupVisibility(true);
            setupConfirm_->setEnabled(false);
            return;
        }
        if (setupCampChoice_ < 0 || setupGoalChoice_ < 0) return;
        sendJson(Json{
            {"type", "setup"},
            {"revision", impl_->state.value("revision", 0)},
            {"side", setupCampChoice_ ? "back" : "front"},
            {"goal", setupGoalChoice_ + 1}
        }.dump());
    });
    sb->addWidget(setupConfirm_, 0, Qt::AlignCenter);
    sb->addStretch();

    // 1: Play pane
    playPane_ = new QWidget;
    matchBody_->addWidget(playPane_);
    auto* pb = new QHBoxLayout(playPane_);
    pb->setContentsMargins(0, 0, 0, 0);
    pb->setSpacing(8);

    auto* left = new QVBoxLayout;
    pb->addLayout(left, 1);
    board_ = new BoardView;
    left->addWidget(board_, 1);
    connect(fit, &QPushButton::clicked, board_, &BoardView::fit);
    board_->hover = [this](const Placement* p) {
        if (!p) return;
        matchHint_->setText(QString("预计 +%1 分 · 覆盖 %2 角 · 点击落点确认，右键取消")
            .arg(p->points).arg(p->covered.size()));
    };
    board_->cancel = [this] { selectHand(-1, Side::Front); };
    board_->commit = [this](Coord c) {
        if (!impl_->state.is_object() || selectedHand_ < 0) return;
        const auto& hand = impl_->state.at("you").at("hand");
        if (selectedHand_ >= int(hand.size())) return;
        sendJson(Json{
            {"type", "place"},
            {"revision", impl_->state.value("revision", 0)},
            {"cardId", hand[selectedHand_]},
            {"side", selectedSide_ == Side::Front ? "front" : "back"},
            {"x", c.x}, {"y", c.y}
        }.dump());
        selectHand(-1, Side::Front);
    };

    matchHint_ = new QLabel;
    matchHint_->setAlignment(Qt::AlignCenter);
    matchHint_->setFixedHeight(30);
    matchHint_->setStyleSheet("font-size:14px; color:#174c3e; font-weight:bold;");
    left->addWidget(matchHint_);

    auto* rack = new QHBoxLayout;
    for (int i = 0; i < 3; ++i) {
        auto* b = handBtns_[i] = new QPushButton;
        b->setCheckable(true);
        b->setIconSize({140, 88});
        b->setStyleSheet("QPushButton { min-height:92px; max-height:92px; padding:2px; border:2px solid transparent; background:transparent; }"
                         "QPushButton:checked { border-color:#bf802a; background:#f5dc97; }");
        connect(b, &QPushButton::clicked, this, [this, i] { selectHand(i == selectedHand_ ? -1 : i, Side::Front); });
        rack->addWidget(b, 1);
    }
    auto* act = new QVBoxLayout;
    flipBtn_ = new QPushButton("翻面 F");
    flipBtn_->setFixedWidth(78);
    connect(flipBtn_, &QPushButton::clicked, this, [this] {
        if (selectedHand_ >= 0) selectHand(selectedHand_, selectedSide_ == Side::Front ? Side::Back : Side::Front);
    });
    restBtn_ = new QPushButton("休整");
    restBtn_->setFixedWidth(78);
    connect(restBtn_, &QPushButton::clicked, this, [this] {
        sendJson(Json{{"type", "rest"}, {"revision", impl_->state.value("revision", 0)}}.dump());
    });
    act->addWidget(flipBtn_);
    act->addWidget(restBtn_);
    rack->addLayout(act);
    left->addLayout(rack);

    // Sidebar
    auto* side = new QWidget;
    side->setFixedWidth(258);
    side->setStyleSheet("QWidget { background:#efe5ca; border-radius:8px; }");
    auto* sl = new QVBoxLayout(side);
    sl->setContentsMargins(8, 6, 6, 6);
    sl->setSpacing(4);
    auto* topS = new QHBoxLayout;
    scoreBoard_ = new ScoreBoardWidget;
    scoreBoard_->setMinimumSize(76, 114);
    scoreBoard_->setMaximumSize(96, 148);
    topS->addWidget(scoreBoard_);
    auto* rc = new QVBoxLayout;
    auto* rg = new QGridLayout;
    rg->setSpacing(2);
    for (int i = 0; i < 7; ++i) {
        auto* cell = new QHBoxLayout;
        cell->setSpacing(2);
        resIcons_[i] = new QLabel;
        resIcons_[i]->setFixedSize(16, 16);
        if (auto pix = art::symbolIcon(Symbol(i)); !pix.isNull())
            resIcons_[i]->setPixmap(pix.scaled(16, 16, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        resCounts_[i] = new QLabel("0");
        resCounts_[i]->setStyleSheet("font-size:12px; font-weight:bold;");
        cell->addWidget(resIcons_[i]);
        cell->addWidget(resCounts_[i]);
        rg->addLayout(cell, i / 4, i % 4);
    }
    rc->addLayout(rg);
    matchGoalInfo_ = new QLabel;
    matchGoalInfo_->setWordWrap(true);
    matchGoalInfo_->setStyleSheet("font-size:11px; color:#2e4a3f;");
    rc->addWidget(matchGoalInfo_, 1);
    topS->addLayout(rc, 1);
    sl->addLayout(topS);

    for (int kind = 0; kind < 2; ++kind) {
        auto* hdr = new QHBoxLayout;
        auto* lbl = new QLabel(kind ? "黄金/调查" : "资源/野外");
        lbl->setStyleSheet("font-size:12px; font-weight:bold; color:#785129;");
        hdr->addWidget(lbl);
        auto* deckBtn = marketBtns_[kind * 3 + 2] = new QPushButton;
        deckBtn->setCheckable(true);
        deckBtn->setStyleSheet("font-size:11px; min-height:22px; padding:1px 6px;");
        connect(deckBtn, &QPushButton::clicked, this, [this, slot = kind * 3 + 2] {
            sendJson(Json{{"type", "draw"}, {"revision", impl_->state.value("revision", 0)}, {"source", kSourceKeys[slot]}}.dump());
        });
        hdr->addWidget(deckBtn);
        sl->addLayout(hdr);
        auto* mr = new QHBoxLayout;
        for (int j = 0; j < 2; ++j) {
            const int slot = kind * 3 + j;
            auto* b = marketBtns_[slot] = new QPushButton;
            b->setCheckable(true);
            b->setIconSize({104, 66});
            b->setStyleSheet("QPushButton { padding:2px; border:2px solid transparent; background:transparent; }"
                             "QPushButton:checked { border-color:#bf802a; background:#f5dc97; }");
            connect(b, &QPushButton::clicked, this, [this, slot] {
                sendJson(Json{{"type", "draw"}, {"revision", impl_->state.value("revision", 0)}, {"source", kSourceKeys[slot]}}.dump());
            });
            mr->addWidget(b);
        }
        sl->addLayout(mr);
    }
    sl->addStretch();
    pb->addWidget(side);

    // Chat drawer
    matchChatDrawer_ = new QWidget;
    matchChatDrawer_->setFixedWidth(210);
    auto* mc = new QVBoxLayout(matchChatDrawer_);
    mc->setContentsMargins(0, 0, 0, 0);
    mc->setSpacing(4);
    auto* mct = new QLabel("局内聊天");
    mct->setStyleSheet("font-size:13px; font-weight:bold; color:#785129;");
    mc->addWidget(mct);
    matchChat_ = new QTextBrowser;
    matchChat_->setStyleSheet("QTextBrowser { background:#fffaf0; border:1px solid #cbbd99; border-radius:6px; font-size:12px; }");
    mc->addWidget(matchChat_, 1);
    auto* mci = new QHBoxLayout;
    matchChatInput_ = new QLineEdit;
    matchChatInput_->setPlaceholderText("聊一句...");
    auto* mcs = new QPushButton("发");
    mcs->setFixedWidth(40);
    connect(mcs, &QPushButton::clicked, this, [this] { sendChat(matchChatInput_); });
    connect(matchChatInput_, &QLineEdit::returnPressed, this, [this] { sendChat(matchChatInput_); });
    mci->addWidget(matchChatInput_, 1);
    mci->addWidget(mcs);
    mc->addLayout(mci);
    pb->addWidget(matchChatDrawer_);

    // 2: Result pane
    resultPane_ = new QWidget;
    matchBody_->addWidget(resultPane_);
    auto* rb = new QVBoxLayout(resultPane_);
    rb->addStretch();
    matchResultTitle_ = new QLabel;
    matchResultTitle_->setAlignment(Qt::AlignCenter);
    matchResultTitle_->setStyleSheet("background:#164d40; color:#ffdda0; font:bold 22px 'Microsoft YaHei UI'; padding:14px; border-radius:8px;");
    rb->addWidget(matchResultTitle_);
    matchResultDetail_ = new QLabel;
    matchResultDetail_->setAlignment(Qt::AlignCenter);
    matchResultDetail_->setWordWrap(true);
    matchResultDetail_->setStyleSheet("background:#fffaf0; border:1px solid #cbbd99; border-radius:8px; padding:14px; font-size:15px;");
    rb->addWidget(matchResultDetail_);
    auto* backLobby = new QPushButton("返回联机大厅");
    backLobby->setObjectName("play");
    connect(backLobby, &QPushButton::clicked, this, [this] {
        sendJson(R"({"type":"leave_room"})");
        stack_->setCurrentIndex(1);
    });
    rb->addWidget(backLobby, 0, Qt::AlignCenter);
    rb->addStretch();
    confetti_ = new ui::ConfettiOverlay(resultPane_);

    auto* flipKey = new QShortcut(QKeySequence(Qt::Key_F), playPane_);
    flipKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(flipKey, &QShortcut::activated, flipBtn_, &QPushButton::click);
}

void OnlinePage::toggleLocalServer()
{
    if (localServer_.isRunning()) {
        localServer_.stop();
        serverToggleBtn_->setText("启动本地服务器");
        serverStatus_->setText("当前状态：已停止");
        return;
    }
    std::string err;
    const int bound = localServer_.start(serverPortSpin_->value(), 45, &err);
    if (bound <= 0) {
        serverStatus_->setText("启动失败：" + qs(err));
        return;
    }
    portSpin_->setValue(bound);
    serverToggleBtn_->setText("停止本地服务器");
    serverStatus_->setText(QString("运行中 · 端口 %1 · 本机 IP：%2").arg(bound).arg(qs(lan::localIpv4Hint())));
}

void OnlinePage::connectToHub()
{
    const QString nick = nickEdit_->text().trimmed();
    if (nick.isEmpty()) {
        connStatus_->setText("请先输入昵称。");
        return;
    }
    const QString host = hostEdit_->text().trimmed();
    const int port = portSpin_->value();
    connStatus_->setText("正在连接...");
    if (auto pix = art::iconPixmap("connectingIcon.png"); !pix.isNull())
        connIcon_->setPixmap(pix.scaled(18, 18, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    QApplication::processEvents();

    std::string err;
    if (!client_.connectTo(host.toStdString(), port, err)) {
        connStatus_->setText("连接失败：" + qs(err));
        if (auto pix = art::iconPixmap("connectionErrorIcon.png"); !pix.isNull())
            connIcon_->setPixmap(pix.scaled(18, 18, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        return;
    }
    if (auto pix = art::iconPixmap("connectionSuccessfulIcon.png"); !pix.isNull())
        connIcon_->setPixmap(pix.scaled(18, 18, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    connStatus_->setText("已连接，正在登录...");
    client_.sendRaw(Json{{"type", "hello"}, {"name", nick.toStdString()}}.dump());
    pollTimer_.start();
    pingTimer_.start();
}

void OnlinePage::disconnectFromHub(const QString& reason)
{
    pollTimer_.stop();
    pingTimer_.stop();
    client_.disconnect();
    myRoomId_ = 0;
    impl_->room = nullptr;
    impl_->state = nullptr;
    waitingPanel_->hide();
    if (confetti_) confetti_->stop();
    stack_->setCurrentIndex(0);
    connStatus_->setText(reason);
}

void OnlinePage::sendJson(const std::string& dumped)
{
    if (!client_.sendRaw(dumped)) disconnectFromHub("与服务器连接已断开。");
}

void OnlinePage::sendChat(QLineEdit* input)
{
    const QString text = input->text().trimmed();
    if (text.isEmpty()) return;
    sendJson(Json{{"type", "chat"}, {"text", text.toStdString()}}.dump());
    input->clear();
}

void OnlinePage::pollNetwork()
{
    bool disconnected = false;
    for (const auto& line : client_.poll(disconnected)) {
        handleMessage(line);
    }
    if (disconnected) disconnectFromHub("与服务器连接已断开（可用同名重连恢复对局）。");
}

void OnlinePage::appendChat(const QString& time, const QString& sender, const QString& text, bool system, const QString& scope)
{
    const bool isSelf = !system && sender.toStdString() == myName_;
    const QString color = system ? "#7f8c8d" : (isSelf ? "#174f40" : "#8b4513");
    const QString html = QString("<span style='color:#999'>[%1]</span> <b style='color:%2'>%3</b>: %4")
        .arg(time.toHtmlEscaped(), color, sender.toHtmlEscaped(), text.toHtmlEscaped());
    if (scope == "lobby" || stack_->currentIndex() == 1) lobbyChat_->append(html);
    if (scope == "room") {
        matchChat_->append(html);
        if (stack_->currentIndex() == 2 && !matchChatDrawer_->isVisible()) {
            ++unreadChat_;
            chatToggleBtn_->setText(QString("聊天 (%1)").arg(unreadChat_));
        }
    }
}

void OnlinePage::handleMessage(const std::string& raw)
{
    auto msg = Json::parse(raw, nullptr, false);
    if (!msg.is_object()) return;
    const std::string type = msg.value("type", "");

    auto renderRooms = [this](const Json& rooms) {
        impl_->rooms = rooms;
        roomList_->clear();
        for (const auto& r : rooms) {
            const int id = r.at("id").get<int>();
            const bool canRejoin = r.value("canRejoin", false);
            const bool started = r.value("started", false);
            const bool finished = r.value("finished", false);
            const QString status = finished ? "已结束" : (canRejoin ? "可重连" : (started ? "进行中" : "等待中"));
            const QString label = QString("#%1  %2   [基础 102]   %3/%4   %5")
                .arg(id)
                .arg(qs(r.value("title", "")))
                .arg(r.at("count").get<int>()).arg(r.at("target").get<int>()).arg(status);
            auto* item = new QListWidgetItem(label, roomList_);
            item->setData(Qt::UserRole, id);
            if (canRejoin) item->setForeground(QColor("#b45309"));
        }
    };

    if (type == "welcome") {
        myName_ = msg.value("name", "");
        lobbyUser_->setText(QString("大厅   ·   当前玩家：%1").arg(qs(myName_)));
        lobbyChat_->clear();
        matchChat_->clear();
        renderRooms(msg.at("rooms"));
        waitingPanel_->hide();
        stack_->setCurrentIndex(1);
    } else if (type == "rooms") {
        renderRooms(msg.at("rooms"));
    } else if (type == "left_room") {
        myRoomId_ = 0;
        impl_->room = nullptr;
        impl_->state = nullptr;
        waitingPanel_->hide();
        if (confetti_) confetti_->stop();
        renderRooms(msg.at("rooms"));
        stack_->setCurrentIndex(1);
    } else if (type == "room") {
        impl_->room = msg;
        myRoomId_ = msg.at("roomId").get<int>();
        waitingPanel_->show();
        roomHeader_->setText(QString("房间 #%1 · %2\n官方基础 102 · %3/%4 人")
            .arg(myRoomId_).arg(qs(msg.value("title", "")))
            .arg(msg.at("players").size()).arg(msg.at("target").get<int>()));
        const std::size_t mySeat = msg.at("seat").get<std::size_t>();
        QStringList lines;
        std::array<bool, 4> taken{};
        int myColor = 0;
        for (std::size_t i = 0; i < msg.at("players").size(); ++i) {
            const auto& pl = msg.at("players")[i];
            const int c = pl.at("color").get<int>() % 4;
            if (i != mySeat) taken[c] = true;
            else myColor = c;
            lines << QString("%1. %2  [%3棋]%4")
                .arg(i + 1).arg(qs(pl.at("name").get<std::string>()), kColorNames[c], i == 0 ? " ★房主" : "");
        }
        roomPlayers_->setText(lines.join("\n"));
        for (int c = 0; c < 4; ++c) {
            waitColors_[c]->setEnabled(!taken[c]);
            waitColors_[c]->setChecked(c == myColor);
        }
        const bool isHost = msg.value("host", false);
        const bool full = msg.at("players").size() == msg.at("target").get<std::size_t>();
        startBtn_->setVisible(isHost);
        startBtn_->setEnabled(isHost && full);
        stack_->setCurrentIndex(1);
    } else if (type == "state") {
        const bool entering = stack_->currentIndex() != 2 || impl_->lastRevision == 0;
        const std::size_t mySeat = msg.at("seat").get<std::size_t>();
        const std::size_t myTiles = msg.at("publicBoards").at(mySeat).size();
        const bool animateNewest = !entering && myTiles > impl_->lastMyTileCount && viewedSeat_ == mySeat;
        const int prevRev = impl_->lastRevision;
        impl_->state = msg;
        impl_->lastRevision = msg.value("revision", 0);
        impl_->lastMyTileCount = myTiles;
        myRoomId_ = msg.at("roomId").get<int>();
        if (entering) viewedSeat_ = mySeat;
        stack_->setCurrentIndex(2);
        refreshMatchUi(entering || prevRev == 0, animateNewest);
    } else if (type == "chat") {
        appendChat(qs(msg.value("time", "")), qs(msg.value("sender", "")),
                   qs(msg.value("text", "")), msg.value("system", false), qs(msg.value("scope", "lobby")));
    } else if (type == "error") {
        const QString m = qs(msg.value("message", "请求失败"));
        if (stack_->currentIndex() == 0) connStatus_->setText(m);
        else if (stack_->currentIndex() == 2) matchHint_->setText("提示：" + m);
        else lobbyChat_->append("<span style='color:#b03a2e'>[提示] " + m.toHtmlEscaped() + "</span>");
    }
}

void OnlinePage::updateSetupVisibility(bool reveal)
{
    setupGoalsLabel_->setVisible(reveal);
    for (auto* b : setupOffers_) b->setVisible(reveal);
    for (auto* l : setupHandLabels_) l->setVisible(reveal);
    for (auto* b : setupCamps_) b->setEnabled(!reveal);
    setupConfirm_->setText(reveal ? "确认起始牌与秘密目标" : "锁定起始牌，再看手牌与目标");
}

void OnlinePage::switchBoardView(std::size_t seat, bool reset)
{
    if (!impl_->state.is_object()) return;
    viewedSeat_ = seat;
    for (int i = 0; i < 4; ++i) seatTabs_[i]->setChecked(std::size_t(i) == seat);
    std::vector<BoardView::Tile> tiles;
    for (const auto& t : impl_->state.at("publicBoards").at(seat)) {
        tiles.push_back({{t.at("x").get<int>(), t.at("y").get<int>()},
                         t.at("cardId").get<CardId>(),
                         t.at("side") == "front" ? Side::Front : Side::Back});
    }
    board_->loadTiles(impl_->catalog(), tiles, reset, false);
    const std::size_t mySeat = impl_->state.at("seat").get<std::size_t>();
    if (seat != mySeat) {
        board_->select(nullptr, Side::Front, {});
        const auto& pl = impl_->state.at("players")[seat];
        matchHint_->setText(QString("正在查看 %1 的公开棋盘（手牌 %2 张已隐私隐藏）")
            .arg(qs(pl.at("name").get<std::string>())).arg(pl.at("handSize").get<int>()));
    } else {
        selectHand(selectedHand_, selectedSide_);
    }
}

void OnlinePage::selectHand(int idx, Side side)
{
    if (!impl_->state.is_object()) return;
    const auto& s = impl_->state;
    const std::size_t mySeat = s.at("seat").get<std::size_t>();
    const bool myTurn = !s.at("actor").is_null() && s.at("actor").get<std::size_t>() == mySeat;
    const bool placing = myTurn && s.value("phase", "") == "place" && viewedSeat_ == mySeat;
    const int prevIdx = selectedHand_;
    const Side prevSide = selectedSide_;
    selectedHand_ = placing ? idx : -1;
    selectedSide_ = side;

    const auto& hand = s.at("you").at("hand");
    for (int i = 0; i < 3; ++i) {
        const bool present = i < int(hand.size());
        handBtns_[i]->setVisible(present);
        handBtns_[i]->setEnabled(placing);
        handBtns_[i]->setChecked(i == selectedHand_);
        if (!present) continue;
        const auto& card = impl_->catalog().at(hand[i].get<CardId>());
        const Side f = (i == selectedHand_) ? selectedSide_ : Side::Front;
        const QPixmap pix = cardImage(card, f);
        if (i == selectedHand_ && prevIdx == idx && prevSide != side) {
            ui::flipCardButton(handBtns_[i], pix, {140, 88});
        } else {
            handBtns_[i]->setIcon(QIcon(pix));
            handBtns_[i]->setIconSize({140, 88});
        }
    }
    flipBtn_->setEnabled(selectedHand_ >= 0);

    if (selectedHand_ < 0 || !placing) {
        board_->select(nullptr, Side::Front, {});
        return;
    }
    const CardId cid = hand[selectedHand_].get<CardId>();
    bool lacks = false;
    auto opts = computeLocalPreviews(impl_->catalog(), s.at("publicBoards").at(mySeat), cid, selectedSide_, lacks);
    board_->select(&impl_->catalog().at(cid), selectedSide_, std::move(opts));
    if (lacks) {
        ui::shakeWidget(handBtns_[selectedHand_]);
        matchHint_->setText("资源不足，请翻面或换牌");
    } else if (board_->options().empty()) {
        matchHint_->setText("当前牌面无合法落点，请翻面或换牌");
    } else {
        matchHint_->setText("悬停预览预计得分，点击 ＋ 放置，右键取消");
    }
}

void OnlinePage::refreshMatchUi(bool resetView, bool animateNewest)
{
    const auto& s = impl_->state;
    const std::size_t mySeat = s.at("seat").get<std::size_t>();
    const std::size_t first = s.value("firstPlayer", std::size_t(0));
    const std::string phase = s.value("phase", "");
    const auto& players = s.at("players");

    bool myTurn = false;
    bool actorOffline = false;
    QString actorName;
    if (!s.at("actor").is_null()) {
        const auto a = s.at("actor").get<std::size_t>();
        myTurn = (a == mySeat);
        actorName = qs(players[a].at("name").get<std::string>());
        actorOffline = !players[a].value("online", true);
    }
    matchStatus_->setText(QString("第 %1 轮  ·  %2  ·  %3")
        .arg(s.value("round", 1))
        .arg(phase == "setup" ? "开局准备" : phase == "place" ? "放牌" : phase == "draw" ? "补牌" : "已结束")
        .arg(phase == "finished" ? "对局完成" : (myTurn ? "轮到你！" : ("等待 " + actorName + (actorOffline ? "（已掉线）" : "")))));
    skipOfflineBtn_->setVisible(actorOffline && phase != "finished");

    std::vector<PawnEntry> pawns;
    for (std::size_t i = 0; i < 4; ++i) {
        seatTabs_[i]->setVisible(i < players.size());
        if (i >= players.size()) continue;
        const auto& pl = players[i];
        const int col = pl.at("color").get<int>() % 4;
        const bool on = pl.value("online", true);
        seatTabs_[i]->setText(QString("%1%2 (%3)%4")
            .arg(i == first ? "★ " : "", qs(pl.at("name").get<std::string>()))
            .arg(pl.at("immediate").get<int>()).arg(on ? "" : " 离线"));
        seatTabs_[i]->setIcon(QIcon(art::tokenPixmap(col)));
        seatTabs_[i]->setIconSize({18, 18});
        seatTabs_[i]->setChecked(i == viewedSeat_);
        pawns.push_back({int(i), col, pl.at("immediate").get<int>(), i == first, qs(pl.at("name").get<std::string>())});
    }
    scoreBoard_->setEntries(pawns, !resetView);

    if (phase == "finished" && s.contains("result")) {
        const auto& res = s.at("result");
        QStringList winners, rows;
        bool iWon = false;
        for (const auto& w : res.at("winners")) {
            const auto wi = w.get<std::size_t>();
            if (wi == mySeat) iWon = true;
            winners << qs(res.at("rows")[wi].at("name").get<std::string>());
        }
        matchResultTitle_->setText(QString("★  %1  ·  %2")
            .arg(res.at("winners").size() > 1 ? "并列获胜" : "获胜", winners.join(" / ")));
        for (const auto& r : res.at("rows")) {
            rows << QString("%1   即时 %2   总分 %3")
                .arg(qs(r.at("name").get<std::string>())).arg(r.at("immediate").get<int>()).arg(r.at("total").get<int>());
        }
        matchResultDetail_->setText(rows.join("\n"));
        matchBody_->setCurrentWidget(resultPane_);
        if (iWon && confetti_) confetti_->start();
        return;
    }

    const auto& you = s.at("you");
    if (phase == "setup") {
        matchBody_->setCurrentWidget(setupPane_);
        matchCampTitle_->setText(myTurn ? "轮到你：选择起始牌与秘密目标" : ("等待 " + actorName + " 完成开局选择..."));
        const auto& camp = impl_->catalog().at(you.at("camp").get<CardId>());
        for (int i = 0; i < 2; ++i) {
            setupCamps_[i]->setIcon(QIcon(cardImage(camp, i ? Side::Back : Side::Front)));
            setupCamps_[i]->setVisible(myTurn);
        }
        if (you.contains("offeredGoals")) {
            const auto& objs = impl_->objectives();
            for (int i = 0; i < 2; ++i) {
                const auto& g = objs.at(you.at("offeredGoals")[i].get<std::size_t>());
                setupOffers_[i]->setIcon(QIcon(goalPix(g)));
            }
            QStringList pg;
            for (const auto& gid : s.at("publicGoals")) pg << qs(objs.at(gid.get<std::size_t>()).name);
            setupGoalsLabel_->setText("公共目标：" + pg.join("   ·   "));
        }
        const auto& hand = you.at("hand");
        for (int i = 0; i < 3; ++i) {
            if (i < int(hand.size()))
                setupHandLabels_[i]->setPixmap(cardImage(impl_->catalog().at(hand[i].get<CardId>()), Side::Front).scaledToWidth(140, Qt::SmoothTransformation));
        }
        if (myTurn && !setupLocked_) updateSetupVisibility(false);
        else if (!myTurn) {
            setupCampChoice_ = setupGoalChoice_ = -1;
            setupLocked_ = false;
            setupConfirm_->setEnabled(false);
            updateSetupVisibility(false);
        }
        setupConfirm_->setVisible(myTurn);
        return;
    }

    matchBody_->setCurrentWidget(playPane_);
    const auto& vis = you.at("visible");
    for (int i = 0; i < 7; ++i) resCounts_[i]->setText(QString::number(vis[i].get<int>()));
    {
        const auto& objs = impl_->objectives();
        QStringList gl;
        for (const auto& gid : s.at("publicGoals")) gl << "公: " + qs(objs.at(gid.get<std::size_t>()).name);
        if (you.contains("privateGoal")) gl << "私: " + qs(objs.at(you.at("privateGoal").get<std::size_t>()).name);
        matchGoalInfo_->setText(gl.join("\n"));
    }

    const bool drawing = myTurn && phase == "draw";
    const auto& market = s.at("market");
    for (int i = 0; i < 6; ++i) {
        auto* b = marketBtns_[i];
        const auto& slot = market[i];
        if (i % 3 == 2) {
            const int cnt = slot.at("count").get<int>();
            b->setIcon({});
            b->setText(QString("暗抽 %1").arg(cnt));
            if (slot.contains("topKingdom")) {
                const auto k = static_cast<Symbol>(slot.at("topKingdom").get<int>());
                if (auto back = art::deckBackPixmap(i < 3 ? Kind::Field : Kind::Survey, k); !back.isNull()) {
                    b->setIcon(QIcon(back)); b->setIconSize({32, 21});
                }
            }
            b->setEnabled(drawing && cnt > 0);
            b->setChecked(drawing && cnt > 0);
        } else if (!slot.at("cardId").is_null()) {
            b->setIcon(QIcon(cardImage(impl_->catalog().at(slot.at("cardId").get<CardId>()), Side::Front)));
            b->setText({});
            b->setEnabled(drawing);
            b->setChecked(drawing);
        } else {
            b->setIcon({}); b->setText("空"); b->setEnabled(false); b->setChecked(false);
        }
    }

    restBtn_->setVisible(myTurn && phase == "place" && you.value("canRest", false));
    std::vector<BoardView::Tile> tiles;
    for (const auto& t : s.at("publicBoards").at(viewedSeat_)) {
        tiles.push_back({{t.at("x").get<int>(), t.at("y").get<int>()},
                         t.at("cardId").get<CardId>(),
                         t.at("side") == "front" ? Side::Front : Side::Back});
    }
    board_->loadTiles(impl_->catalog(), tiles, resetView, animateNewest);
    selectHand(-1, Side::Front);
    if (viewedSeat_ == mySeat) {
        if (drawing) matchHint_->setText("请在右侧选择一张明牌或暗抽补牌");
        else if (myTurn) matchHint_->setText("轮到你！请选择一张手牌（F 翻面）");
        else matchHint_->setText("等待 " + actorName + " 行动，可点击上方玩家标签查看对方公开棋盘");
    }
}
