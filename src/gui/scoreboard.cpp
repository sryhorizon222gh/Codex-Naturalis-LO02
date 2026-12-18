#include "scoreboard.hpp"
#include "assets.hpp"
#include "settings.hpp"
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
// Exact 0-29 track centers from Demo ScoreBoardView.java (reference width = 250, origin = center).
constexpr std::array<std::pair<double, double>, 30> kTrack{{
    {-60, 215}, {0, 215}, {60, 215},
    {90, 160}, {30, 160}, {-30, 160}, {-90, 160},
    {-90, 105}, {-30, 105}, {30, 105}, {90, 105},
    {90, 50}, {30, 50}, {-30, 50}, {-90, 50},
    {-90, -5}, {-30, -5}, {30, -5}, {90, -5},
    {90, -60}, {0, -80}, {-90, -60},
    {-90, -110}, {-90, -165}, {-55, -210},
    {0, -220}, {55, -210}, {90, -165},
    {90, -110}, {0, -150},
}};
}  // namespace

ScoreBoardWidget::ScoreBoardWidget(QWidget* parent)
    : QWidget(parent)
{
    setCursor(Qt::PointingHandCursor);
    setMinimumSize(110, 200);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    timer_.setInterval(16);
    connect(&timer_, &QTimer::timeout, this, &ScoreBoardWidget::stepAnimation);
}

QPointF ScoreBoardWidget::trackOffset(int score)
{
    const int idx = std::clamp(score, 0, 29);
    return {kTrack[idx].first, kTrack[idx].second};
}

void ScoreBoardWidget::setEntries(const std::vector<PawnEntry>& entries, bool animate)
{
    const int stepMs = ui::animMs(135);
    const bool doAnim = animate && stepMs > 0 && !states_.empty();
    hopDurationMs_ = std::max(30, stepMs);

    std::vector<AnimState> next;
    next.reserve(entries.size());
    bool anyHop = false;

    for (const auto& e : entries) {
        const int clamped = std::clamp(e.score, 0, 29);
        AnimState st;
        st.seat = e.seat;
        st.color = e.color;
        st.first = e.first;
        st.name = e.name;
        st.targetScore = clamped;

        int prevScore = clamped;
        if (doAnim) {
            for (const auto& old : states_) {
                if (old.seat == e.seat) {
                    prevScore = old.hopping ? old.toScore : old.targetScore;
                    break;
                }
            }
        }
        if (doAnim && prevScore != clamped) {
            st.fromScore = prevScore;
            st.toScore = prevScore + (clamped > prevScore ? 1 : -1);
            st.hopping = true;
            st.progress = 0.0;
            anyHop = true;
        } else {
            st.fromScore = clamped;
            st.toScore = clamped;
            st.hopping = false;
            st.progress = 1.0;
        }
        next.push_back(st);
    }

    states_ = std::move(next);
    QStringList tip;
    for (const auto& e : entries) {
        tip << QString("%1%2：%3 分").arg(e.first ? "★ " : "", e.name).arg(e.score);
    }
    setToolTip(tip.join("\n"));

    if (anyHop) {
        clock_.restart();
        if (!timer_.isActive()) timer_.start();
    } else {
        timer_.stop();
    }
    update();
}

void ScoreBoardWidget::snapAll()
{
    for (auto& st : states_) {
        st.fromScore = st.toScore = st.targetScore;
        st.hopping = false;
        st.progress = 1.0;
    }
    timer_.stop();
    update();
}

void ScoreBoardWidget::stepAnimation()
{
    const double dt = static_cast<double>(clock_.restart()) / static_cast<double>(hopDurationMs_);
    bool anyActive = false;
    for (auto& st : states_) {
        if (!st.hopping) continue;
        st.progress += dt;
        while (st.progress >= 1.0 && st.hopping) {
            st.fromScore = st.toScore;
            if (st.fromScore == st.targetScore) {
                st.hopping = false;
                st.progress = 1.0;
            } else {
                st.toScore = st.fromScore + (st.targetScore > st.fromScore ? 1 : -1);
                st.progress -= 1.0;
            }
        }
        if (st.hopping) anyActive = true;
    }
    if (!anyActive) timer_.stop();
    update();
}

void ScoreBoardWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    const QPixmap board = art::uiPixmap(QStringLiteral("scoreboard.png"));
    if (board.isNull()) {
        p.fillRect(rect(), QColor("#e7dec4"));
        return;
    }

    const QSizeF scaled = QSizeF(board.size()).scaled(QSizeF(size()) - QSizeF(6, 6), Qt::KeepAspectRatio);
    const QRectF target(
        (width() - scaled.width()) * 0.5,
        (height() - scaled.height()) * 0.5,
        scaled.width(),
        scaled.height());
    p.drawPixmap(target, board, board.rect());

    const double unit = target.width() / 250.0;
    const QPointF origin = target.center();
    const double pawnSize = 44.0 * unit;

    std::array<int, 30> stackCount{};
    for (const auto& st : states_) {
        QPointF pos;
        double scale = 1.0;
        if (st.hopping) {
            const double t = std::clamp(st.progress, 0.0, 1.0);
            const QPointF a = trackOffset(st.fromScore);
            const QPointF b = trackOffset(st.toScore);
            pos = a + (b - a) * t;
            const double arc = std::sin(t * 3.14159265358979323846);
            pos.ry() -= 28.0 * arc;
            scale = 1.0 + 0.28 * arc;
        } else {
            pos = trackOffset(st.targetScore);
            const int layer = stackCount[st.targetScore]++;
            pos.ry() -= layer * 7.5;
            pos.rx() += layer * 3.5;
        }

        const QPointF center = origin + pos * unit;
        const double d = pawnSize * scale;
        const QRectF pawnRect(center.x() - d * 0.5, center.y() - d * 0.5, d, d);

        // Soft drop shadow
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(pawnRect.translated(1.5 * unit, 2.5 * unit));

        if (const QPixmap tok = art::tokenPixmap(st.color); !tok.isNull()) {
            p.drawPixmap(pawnRect, tok, tok.rect());
        } else {
            static const QColor fallback[]{"#c0392b", "#2980b9", "#27ae60", "#d4ac0d"};
            p.setBrush(fallback[st.color % 4]);
            p.drawEllipse(pawnRect);
        }

        if (st.first) {
            if (const QPixmap black = art::tokenPixmap(4); !black.isNull()) {
                const double bd = d * 0.48;
                p.drawPixmap(QRectF(pawnRect.right() - bd * 0.72, pawnRect.top() - bd * 0.25, bd, bd), black, black.rect());
            }
        }
    }
}

void ScoreBoardWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && clicked) {
        clicked();
    }
    QWidget::mouseReleaseEvent(e);
}
