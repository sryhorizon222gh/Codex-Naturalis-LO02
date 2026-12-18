#include "fulltable.hpp"
#include "assets.hpp"
#include "boardview.hpp"
#include "cardart.hpp"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>

using namespace canopy;

namespace {
QPixmap renderMiniBoard(const Game& game, std::size_t seat, QSize targetSize)
{
    QPixmap pix(targetSize);
    pix.fill(QColor(12, 34, 29, 210));
    struct Placed { Coord c; CardId id; Side side; };
    std::vector<Placed> tiles;
    for (const auto& ev : game.events()) {
        if (auto* e = std::get_if<CampPlaced>(&ev); e && e->seat == seat) tiles.push_back({{0, 0}, e->card, e->side});
        if (auto* e = std::get_if<CardPlaced>(&ev); e && e->seat == seat) tiles.push_back({e->where, e->card, e->side});
    }
    if (tiles.empty()) return pix;

    constexpr double w = 240.0, h = 152.0;
    double minX = std::numeric_limits<double>::max(), minY = minX;
    double maxX = std::numeric_limits<double>::lowest(), maxY = maxX;
    for (const auto& t : tiles) {
        const QPointF pt = BoardView::center(t.c);
        minX = std::min(minX, pt.x() - w * 0.5);
        maxX = std::max(maxX, pt.x() + w * 0.5);
        minY = std::min(minY, pt.y() - h * 0.5);
        maxY = std::max(maxY, pt.y() + h * 0.5);
    }
    const double spanX = std::max(1.0, maxX - minX + 36.0);
    const double spanY = std::max(1.0, maxY - minY + 36.0);
    const double scale = std::min({0.95, (targetSize.width() - 16.0) / spanX, (targetSize.height() - 16.0) / spanY});

    QPainter p(&pix);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.translate(targetSize.width() * 0.5, targetSize.height() * 0.5);
    p.scale(scale, scale);
    p.translate(-(minX + maxX) * 0.5, -(minY + maxY) * 0.5);
    for (const auto& t : tiles) {
        const QPointF pt = BoardView::center(t.c);
        art::drawCard(p, QRectF(pt.x() - w * 0.5, pt.y() - h * 0.5, w, h), game.catalog().at(t.id), t.side);
    }
    return pix;
}
}  // namespace

FullTableView::FullTableView(QWidget* parent)
    : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 14);
    root->setSpacing(10);

    auto* top = new QHBoxLayout;
    title_ = new QLabel("全桌俯瞰   /   公开棋盘总览");
    title_->setStyleSheet("font:bold 20px 'Microsoft YaHei UI'; color:#fff4d4;");
    top->addWidget(title_, 1);

    auto* back = new QPushButton("返回我的棋盘   M / Esc");
    back->setCursor(Qt::PointingHandCursor);
    back->setStyleSheet("QPushButton { background:#174f40; color:#fff5dc; border:1px solid #d4b06a; border-radius:6px; padding:7px 16px; font-weight:bold; }"
                        "QPushButton:hover { background:#286a55; }");
    connect(back, &QPushButton::clicked, this, [this] { if (closeView) closeView(); });
    top->addWidget(back);
    root->addLayout(top);

    grid_ = new QGridLayout;
    grid_->setSpacing(12);
    root->addLayout(grid_, 1);

    for (int i = 0; i < 4; ++i) {
        auto& c = cards_[i];
        c.frame = new QWidget;
        c.frame->setStyleSheet("QWidget#seatCard { background:rgba(247,241,224,232); border:2px solid #b89452; border-radius:10px; }");
        c.frame->setObjectName("seatCard");
        auto* box = new QVBoxLayout(c.frame);
        box->setContentsMargins(10, 8, 10, 8);
        box->setSpacing(6);

        auto* hdr = new QHBoxLayout;
        c.token = new QLabel;
        c.token->setFixedSize(26, 26);
        hdr->addWidget(c.token);
        c.firstBadge = new QLabel;
        c.firstBadge->setFixedSize(20, 20);
        c.firstBadge->setToolTip("本局随机先手");
        hdr->addWidget(c.firstBadge);
        c.header = new QLabel;
        c.header->setStyleSheet("font:bold 15px 'Microsoft YaHei UI'; color:#164d40;");
        hdr->addWidget(c.header, 1);
        c.openBtn = new QPushButton("放大查看");
        c.openBtn->setCursor(Qt::PointingHandCursor);
        c.openBtn->setStyleSheet("QPushButton { background:#fffaf0; border:1px solid #cbbd99; border-radius:5px; padding:3px 10px; font-size:13px; color:#193f35; }"
                                 "QPushButton:hover { background:#f0e4c6; }");
        hdr->addWidget(c.openBtn);
        box->addLayout(hdr);

        c.preview = new QLabel;
        c.preview->setAlignment(Qt::AlignCenter);
        c.preview->setMinimumHeight(140);
        c.preview->setStyleSheet("background:#0c221d; border-radius:6px; color:#fff4d4; font-size:14px;");
        box->addWidget(c.preview, 1);

        c.meta = new QLabel;
        c.meta->setStyleSheet("font-size:13px; color:#536b5f;");
        box->addWidget(c.meta);

        grid_->addWidget(c.frame, i / 2, i % 2);
    }
}

void FullTableView::load(const Game& game, std::size_t viewerSeat, const std::array<int, 4>& colors)
{
    const auto scores = game.scores();
    const std::size_t count = std::min<std::size_t>(scores.size(), 4);
    const std::size_t first = game.firstPlayer();

    for (std::size_t i = 0; i < 4; ++i) {
        auto& c = cards_[i];
        c.frame->setVisible(i < count);
        if (i >= count) continue;

        const bool isBot = game.rival().has_value() && i == 1;
        const bool isSelf = !isBot && i == viewerSeat;
        const bool isFirst = !isBot && i == first;
        const int col = colors[i];

        if (auto tok = art::tokenPixmap(col); !tok.isNull())
            c.token->setPixmap(tok.scaled(26, 26, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        c.firstBadge->setVisible(isFirst);
        if (isFirst) {
            if (auto bk = art::tokenPixmap(4); !bk.isNull())
                c.firstBadge->setPixmap(bk.scaled(20, 20, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }

        c.header->setText(QString("%1%2   ·   %3 分")
            .arg(QString::fromStdString(scores[i].name), isSelf ? "（当前视角）" : "")
            .arg(scores[i].immediate));

        c.frame->setStyleSheet(isSelf
            ? "QWidget#seatCard { background:rgba(255,250,236,245); border:3px solid #d49b38; border-radius:10px; }"
            : "QWidget#seatCard { background:rgba(247,241,224,230); border:2px solid #8f7748; border-radius:10px; }");

        c.openBtn->disconnect();
        c.openBtn->setVisible(!isBot);
        connect(c.openBtn, &QPushButton::clicked, this, [this, i] {
            if (inspectSeat) inspectSeat(i);
        });

        if (isBot) {
            const auto& rival = *game.rival();
            QStringList counts;
            for (int k = 0; k < 4; ++k)
                counts << art::name(Symbol(k)) + " " + QString::number(rival.habitatVisits[k]);
            c.preview->setPixmap({});
            c.preview->setText(QString("Tybor 自动对手\n\n%1\n\n无铺牌棋盘，按列收集")
                .arg(counts.join("   ·   ")));
            c.meta->setText("公开收集状态");
        } else {
            const QSize sz(std::max(320, width() / 2 - 80), std::max(180, height() / (count <= 2 ? 1 : 2) - 180));
            c.preview->setPixmap(renderMiniBoard(game, i, sz).scaled(sz, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            const auto& p = game.playerAt(i);
            const auto vis = p.board.visible(game.catalog());
            QStringList res;
            for (int k = 0; k < 4; ++k)
                if (vis[k]) res << art::name(Symbol(k)) + QString::number(vis[k]);
            c.meta->setText(QString("手牌 %1 张（隐私隐藏） · 秘密目标 1 张（隐藏） · 已落 %2 张%3")
                .arg(p.hand.size())
                .arg(p.board.tiles().size())
                .arg(res.isEmpty() ? "" : " · " + res.join(" ")));
        }
    }

    // Re-pack cleanly for 2 players side-by-side vs 3-4 players 2x2.
    for (int i = 0; i < 4; ++i) grid_->removeWidget(cards_[i].frame);
    if (count <= 2) {
        grid_->addWidget(cards_[0].frame, 0, 0);
        if (count == 2) grid_->addWidget(cards_[1].frame, 0, 1);
    } else {
        for (std::size_t i = 0; i < count; ++i) grid_->addWidget(cards_[i].frame, int(i / 2), int(i % 2));
    }
}

void FullTableView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (const QPixmap bg = art::uiPixmap(QStringLiteral("background.jpg")); !bg.isNull()) {
        const QPixmap scaled = bg.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawPixmap(rect(), scaled,
                     QRect((scaled.width() - width()) / 2, (scaled.height() - height()) / 2, width(), height()));
        p.fillRect(rect(), QColor(14, 24, 20, 175));
    } else {
        p.fillRect(rect(), QColor("#103e37"));
    }
}
