#pragma once
#include "core/game.hpp"
#include <QGraphicsView>
#include <functional>

class BoardView final : public QGraphicsView {
public:
    using Options = std::vector<std::pair<canopy::Coord,canopy::Placement>>;
    BoardView();
    void load(const canopy::Game& game, std::size_t seat, bool reset);
    void select(const canopy::Card* card, canopy::Side face, Options choices);
    void fit();
    void zoom(double factor, QPoint anchor);
    std::function<void(const canopy::Placement*)> hover;
    std::function<void(canopy::Coord)> commit;
    std::function<void()> cancel;
    std::function<void(int)> zoomed;
    static QPointF center(canopy::Coord pos);
    const Options& options() const { return moves; }
protected:
    void drawBackground(QPainter*,const QRectF&) override;
    void drawForeground(QPainter*,const QRectF&) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void hideEvent(QHideEvent*) override;
    void leaveEvent(QEvent*) override;
    void wheelEvent(QWheelEvent*) override;
private:
    Options moves;
    QPixmap ghost;
    int hot=-1;
    QPoint press,last;
    bool pressed=false, dragging=false;
    int hit(QPoint pos) const;
    void highlight(int index);
};
QPixmap cardImage(const canopy::Card&,canopy::Side);
