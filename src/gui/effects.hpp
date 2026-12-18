#pragma once

#include <QElapsedTimer>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <vector>

class QGraphicsPixmapItem;
class QPushButton;

namespace ui {

void shakeWidget(QWidget* target);
void flipCardButton(QPushButton* button, const QPixmap& toPixmap, QSize baseIconSize);
void popBoardItem(QObject* owner, QGraphicsPixmapItem* item, double finalScale);
void pulsePointsToast(QWidget* parent, const QString& text);

class ConfettiOverlay final : public QWidget {
public:
    explicit ConfettiOverlay(QWidget* parent = nullptr);
    void start();
    void stop();

protected:
    void paintEvent(QPaintEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    struct Particle {
        double x = 0, y = 0;
        double vx = 0, vy = 0;
        double angle = 0, spin = 0;
        double size = 14;
        double swayPhase = 0;
        int sprite = 0;
    };

    void spawn(bool randomY);
    void tick();

    std::vector<Particle> particles_;
    QTimer timer_;
    QElapsedTimer clock_;
    double elapsedSec_ = 0.0;
};

}  // namespace ui
