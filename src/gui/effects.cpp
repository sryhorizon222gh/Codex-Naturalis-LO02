#include "effects.hpp"
#include "assets.hpp"
#include "settings.hpp"
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QGraphicsPixmapItem>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>
#include <memory>

namespace ui {

void shakeWidget(QWidget* target)
{
    if (!target) return;
    const int ms = animMs(280);
    if (ms <= 0) return;

    // Avoid overlapping shakes pushing the widget away from its layout slot.
    if (target->property("_shaking").toBool()) return;
    target->setProperty("_shaking", true);

    const QPoint origin = target->pos();
    QPointer<QWidget> guard(target);
    auto* anim = new QVariantAnimation(target);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    QObject::connect(anim, &QVariantAnimation::valueChanged, target, [guard, origin](const QVariant& v) {
        if (!guard) return;
        const double t = v.toDouble();
        const double decay = 1.0 - t;
        const double dx = std::sin(t * 5.0 * 3.14159265358979323846) * 10.0 * decay;
        guard->move(origin.x() + static_cast<int>(std::lround(dx)), origin.y());
    });
    QObject::connect(anim, &QVariantAnimation::finished, target, [guard, origin]() {
        if (!guard) return;
        guard->move(origin);
        guard->setProperty("_shaking", false);
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void flipCardButton(QPushButton* button, const QPixmap& toPixmap, QSize baseIconSize)
{
    if (!button) return;
    const int ms = animMs(210);
    if (ms <= 0 || !button->isVisible()) {
        button->setIcon(QIcon(toPixmap));
        button->setIconSize(baseIconSize);
        return;
    }

    QPointer<QPushButton> guard(button);
    auto* anim = new QVariantAnimation(button);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::InOutSine);
    auto swapped = std::make_shared<bool>(false);
    QObject::connect(anim, &QVariantAnimation::valueChanged, button,
                     [guard, toPixmap, baseIconSize, swapped](const QVariant& v) {
        if (!guard) return;
        const double t = v.toDouble();
        if (t >= 0.5 && !*swapped) {
            *swapped = true;
            guard->setIcon(QIcon(toPixmap));
        }
        const double widthScale = std::max(0.04, std::abs(1.0 - 2.0 * t));
        guard->setIconSize(QSize(std::max(4, int(std::lround(baseIconSize.width() * widthScale))),
                                 baseIconSize.height()));
    });
    QObject::connect(anim, &QVariantAnimation::finished, button, [guard, toPixmap, baseIconSize, swapped]() {
        if (!guard) return;
        if (!*swapped) guard->setIcon(QIcon(toPixmap));
        guard->setIconSize(baseIconSize);
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void popBoardItem(QObject* owner, QGraphicsPixmapItem* item, double finalScale)
{
    if (!owner || !item) return;
    const int ms = animMs(185);
    if (ms <= 0) {
        item->setScale(finalScale);
        return;
    }
    item->setTransformOriginPoint(item->boundingRect().center());
    item->setScale(finalScale * 1.18);
    auto* anim = new QVariantAnimation(owner);
    anim->setObjectName(QStringLiteral("popAnim"));
    anim->setDuration(ms);
    anim->setStartValue(finalScale * 1.18);
    anim->setEndValue(finalScale);
    anim->setEasingCurve(QEasingCurve::OutBack);
    QObject::connect(anim, &QVariantAnimation::valueChanged, owner, [item](const QVariant& v) {
        if (item->scene()) item->setScale(v.toDouble());
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void pulsePointsToast(QWidget* parent, const QString& text)
{
    if (!parent || text.isEmpty() || !parent->isVisible()) return;
    const int ms = animMs(780);
    if (ms <= 0) return;

    auto* toast = new QLabel(text, parent);
    toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    toast->setAttribute(Qt::WA_DeleteOnClose);
    toast->setStyleSheet("QLabel { background:rgba(22,77,64,230); color:#ffe08a; border:2px solid #e6be6a;"
                         " border-radius:16px; padding:6px 18px; font:bold 22px 'Microsoft YaHei UI'; }");
    toast->adjustSize();
    const int startX = (parent->width() - toast->width()) / 2;
    const int startY = std::max(20, parent->height() / 5);
    toast->move(startX, startY);
    auto* eff = new QGraphicsOpacityEffect(toast);
    eff->setOpacity(1.0);
    toast->setGraphicsEffect(eff);
    toast->show();

    QPointer<QLabel> guard(toast);
    auto* anim = new QVariantAnimation(toast);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(anim, &QVariantAnimation::valueChanged, toast, [guard, eff, startX, startY](const QVariant& v) {
        if (!guard) return;
        const double t = v.toDouble();
        guard->move(startX, startY - int(48.0 * t));
        eff->setOpacity(t < 0.65 ? 1.0 : std::max(0.0, 1.0 - (t - 0.65) / 0.35));
    });
    QObject::connect(anim, &QVariantAnimation::finished, toast, [guard]() {
        if (guard) guard->close();
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

ConfettiOverlay::ConfettiOverlay(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    hide();
    timer_.setInterval(16);
    connect(&timer_, &QTimer::timeout, this, &ConfettiOverlay::tick);
}

void ConfettiOverlay::spawn(bool randomY)
{
    auto* rng = QRandomGenerator::global();
    const double w = std::max(400, width());
    const double h = std::max(300, height());
    Particle pt;
    pt.x = rng->bounded(w);
    pt.y = randomY ? -rng->bounded(h * 0.9) : -20.0 - rng->bounded(60.0);
    pt.vx = rng->bounded(80.0) - 40.0;
    pt.vy = 110.0 + rng->bounded(170.0);
    pt.angle = rng->bounded(360.0);
    pt.spin = (rng->bounded(2) ? 1.0 : -1.0) * (90.0 + rng->bounded(240.0));
    pt.size = 10.0 + rng->bounded(14.0);
    pt.swayPhase = rng->bounded(6.28318);
    pt.sprite = rng->bounded(10);
    particles_.push_back(pt);
}

void ConfettiOverlay::start()
{
    if (settings().animFactor() <= 0.0) {
        stop();
        return;
    }
    if (parentWidget()) setGeometry(parentWidget()->rect());
    raise();
    particles_.clear();
    particles_.reserve(180);
    for (int i = 0; i < 180; ++i) spawn(true);
    elapsedSec_ = 0.0;
    clock_.restart();
    show();
    timer_.start();
}

void ConfettiOverlay::stop()
{
    timer_.stop();
    particles_.clear();
    hide();
}

void ConfettiOverlay::tick()
{
    const double speedScale = 1.0 / std::max(0.4, settings().animFactor());
    const double dt = std::min(0.05, clock_.restart() / 1000.0) * speedScale;
    elapsedSec_ += dt;
    const double h = height();
    const bool keepRespawning = elapsedSec_ < 3.6;

    std::size_t alive = 0;
    auto* rng = QRandomGenerator::global();
    for (auto& pt : particles_) {
        pt.x += (pt.vx + std::sin(elapsedSec_ * 3.2 + pt.swayPhase) * 32.0) * dt;
        pt.y += pt.vy * dt;
        pt.vy += 45.0 * dt;
        pt.angle += pt.spin * dt;
        if (pt.y > h + 30.0) {
            if (keepRespawning) {
                pt.x = rng->bounded(std::max(400.0, double(width())));
                pt.y = -20.0;
                pt.vy = 110.0 + rng->bounded(160.0);
                ++alive;
            }
        } else {
            ++alive;
        }
    }
    if (!alive) stop();
    else update();
}

void ConfettiOverlay::paintEvent(QPaintEvent*)
{
    if (particles_.empty()) return;
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    for (const auto& pt : particles_) {
        if (pt.y < -30.0 || pt.y > height() + 30.0) continue;
        p.save();
        p.translate(pt.x, pt.y);
        p.rotate(pt.angle);
        const QRectF r(-pt.size * 0.5, -pt.size * 0.5, pt.size, pt.size);
        if (const QPixmap pix = art::confettiPixmap(pt.sprite); !pix.isNull()) {
            p.drawPixmap(r, pix, pix.rect());
        } else {
            p.fillRect(r, QColor::fromHsv((pt.sprite * 36) % 360, 210, 240));
        }
        p.restore();
    }
}

void ConfettiOverlay::hideEvent(QHideEvent* e)
{
    timer_.stop();
    QWidget::hideEvent(e);
}

}  // namespace ui
