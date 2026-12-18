#include "boardview.hpp"
#include "assets.hpp"
#include "cardart.hpp"
#include "effects.hpp"
#include <QApplication>
#include <QHash>
#include <QGraphicsPixmapItem>
#include <QMouseEvent>
#include <QScrollBar>
#include <QVariantAnimation>
#include <cmath>

using namespace canopy;
namespace {
constexpr double w=240, h=152;
QRectF bounds(Coord c) { return QRectF(-w/2,-h/2,w,h).translated(BoardView::center(c)); }
}

QPixmap cardImage(const Card& card, Side face)
{
    static QHash<int, QPixmap> cache;
    const int key = (card.id << 1) | (face == Side::Back ? 1 : 0);
    if (auto it = cache.find(key); it != cache.end()) return it.value();
    QPixmap pix(600, 380);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    art::drawCard(painter, pix.rect(), card, face);
    cache.insert(key, pix);
    return pix;
}

BoardView::BoardView()
{
    setScene(new QGraphicsScene(this));
    setSceneRect(-18000,-12000,36000,24000);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    setMouseTracking(true);
    setTransformationAnchor(NoAnchor);
    setResizeAnchor(AnchorViewCenter);
    setCursor(Qt::OpenHandCursor);
}

// Corner centers on the 600 x 380 artwork are at (+/-251, +/-141).
QPointF BoardView::center(Coord c) { return {c.x*200.8,c.y*112.8}; }

void BoardView::load(const Game& game,std::size_t seat,bool reset,bool animateNewest)
{
    std::vector<Tile> tiles;
    // Equal-Z scene items paint in insertion order. Map key order loses overlaps.
    for(const auto& event:game.events()) {
        if(auto e=std::get_if<CampPlaced>(&event);e && e->seat==seat) tiles.push_back({{0,0},e->card,e->side});
        if(auto e=std::get_if<CardPlaced>(&event);e && e->seat==seat) tiles.push_back({e->where,e->card,e->side});
    }
    loadTiles(game.catalog(),tiles,reset,animateNewest && tiles.size()>1);
}

void BoardView::loadTiles(const Catalog& catalog,const std::vector<Tile>& tiles,bool reset,bool animateNewest)
{
    for(auto* a:scene()->findChildren<QVariantAnimation*>(QStringLiteral("popAnim"))) {
        a->stop();
        delete a;
    }
    scene()->clear();
    QGraphicsPixmapItem* newest=nullptr;
    for(const auto& t:tiles) {
        auto* item=scene()->addPixmap(cardImage(catalog.at(t.card),t.side));
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setScale(w/600.);
        item->setPos(bounds(t.where).topLeft());
        item->setToolTip(QString::fromStdString(catalog.at(t.card).name));
        newest=item;
    }
    if(animateNewest && newest) ui::popBoardItem(scene(),newest,w/600.);
    if(reset) fit();
}

void BoardView::select(const Card* card, Side face, Options choices)
{
    hot=-1;
    pressed=dragging=false;
    moves=std::move(choices);
    ghost=card?cardImage(*card,face):QPixmap{};
    setCursor(Qt::OpenHandCursor);
    viewport()->update();
}

void BoardView::fit()
{
    auto box=scene()->itemsBoundingRect();
    for(const auto& m:moves) box=box.united(bounds(m.first));
    if(box.isEmpty()) return;
    box.adjust(-16,-16,16,16);
    const double k=std::min({1.08,viewport()->width()/box.width(),viewport()->height()/box.height()});
    resetTransform();
    scale(k,k);
    centerOn(box.center());
    highlight(-1);
    if(zoomed) zoomed(qRound(100*k));
}

void BoardView::zoom(double factor,QPoint anchor)
{
    const auto point=mapToScene(anchor);
    const auto old=transform().m11();
    const auto k=std::clamp(old*factor,0.04,2.2);
    scale(k/old,k/old);
    const QPoint delta=mapFromScene(point)-anchor;
    horizontalScrollBar()->setValue(horizontalScrollBar()->value()+delta.x());
    verticalScrollBar()->setValue(verticalScrollBar()->value()+delta.y());
    highlight(-1);
    if(zoomed) zoomed(qRound(k*100));
}

void BoardView::drawBackground(QPainter* p,const QRectF& area)
{
    const QPixmap bg = art::uiPixmap(QStringLiteral("background.jpg"));
    if (!bg.isNull()) {
        p->save();
        p->resetTransform();
        const QSize vs = viewport()->size();
        static QSize cachedSize;
        static QPixmap cachedBg;
        if (cachedSize != vs && !vs.isEmpty()) {
            cachedSize = vs;
            cachedBg = bg.scaled(vs, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        }
        if (!cachedBg.isNull()) {
            p->drawPixmap(QRect(0, 0, vs.width(), vs.height()), cachedBg,
                          QRect((cachedBg.width() - vs.width()) / 2, (cachedBg.height() - vs.height()) / 2, vs.width(), vs.height()));
        }
        p->fillRect(QRect(0, 0, vs.width(), vs.height()), QColor(12, 34, 28, 168));
        p->restore();
    } else {
        p->fillRect(area,QColor("#103e37"));
    }
    p->setPen(QPen(QColor(220, 198, 146, 52),0));
    const int gap=transform().m11()<.4?120:30;
    for(int x=int(std::floor(area.left()/gap))*gap;x<area.right();x+=gap)
        for(int y=int(std::floor(area.top()/gap))*gap;y<area.bottom();y+=gap) p->drawPoint(x,y);
}

void BoardView::drawForeground(QPainter* p,const QRectF&)
{
    p->save();
    const QPixmap spot = art::uiPixmap(QStringLiteral("availableSpot.png"));
    for(int i=0;i<int(moves.size());++i) {
        const auto box=bounds(moves[i].first).adjusted(3,3,-3,-3);
        if (!spot.isNull() && i != hot) {
            p->setOpacity(0.42);
            p->drawPixmap(box, spot, spot.rect());
            p->setOpacity(1.0);
        }
        p->setPen(QPen(QColor("#efd080"),2,Qt::DashLine));
        p->setBrush(QColor(245,204,98,32));
        p->drawRoundedRect(box,9,9);
        if(i==hot) continue;
        p->setPen(QColor("#ffdf99"));
        QFont f("Georgia"); f.setPixelSize(31); p->setFont(f);
        p->drawText(box,Qt::AlignCenter,"+");
    }
    if(hot>=0) {
        const auto& m=moves.at(hot);
        p->setOpacity(.86);
        p->drawPixmap(bounds(m.first),ghost,ghost.rect());
        p->setOpacity(1);
        p->setPen(QPen(QColor("#ffb665"),3));
        p->setBrush(Qt::NoBrush);
        for(auto [pos,corner]:m.second.covered) {
            const auto offset=corners.at(corner);
            p->drawEllipse(center(pos)+QPointF(offset.x*100.4,offset.y*56.4),17,17);
        }
    }
    p->restore();
}

int BoardView::hit(QPoint pos) const
{
    const auto point=mapToScene(pos);
    for(int i=0;i<int(moves.size());++i)
        if(bounds(moves[i].first).adjusted(20,20,-20,-20).contains(point)) return i;
    return -1;
}

void BoardView::highlight(int index)
{
    if(hot==index) return;
    hot=index;
    setCursor(hot<0?Qt::OpenHandCursor:Qt::PointingHandCursor);
    hover(hot<0?nullptr:&moves[hot].second);
    viewport()->update();
}

void BoardView::mousePressEvent(QMouseEvent* e)
{
    if(e->button()==Qt::RightButton) {if(cancel) cancel();return;}
    if(e->button()!=Qt::LeftButton) return;
    pressed=true; dragging=false; last=press=e->pos();
}

void BoardView::mouseMoveEvent(QMouseEvent* e)
{
    if(pressed && (dragging || (press-e->pos()).manhattanLength()>=QApplication::startDragDistance())) {
        dragging=true;
        highlight(-1);
        setCursor(Qt::ClosedHandCursor);
        const auto shift=last-e->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value()+shift.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value()+shift.y());
        last=e->pos();
    } else highlight(hit(e->pos()));
}

void BoardView::mouseReleaseEvent(QMouseEvent* e)
{
    if(!pressed || e->button()!=Qt::LeftButton) return;
    pressed=false;
    int i=hit(e->pos());
    setCursor(i<0?Qt::OpenHandCursor:Qt::PointingHandCursor);
    if(!dragging && i>=0 && hit(press)==i &&
       (press-e->pos()).manhattanLength()<QApplication::startDragDistance()) commit(moves[i].first);
    else highlight(i);
}

void BoardView::hideEvent(QHideEvent* event)
{
    pressed=dragging=false;
    highlight(-1);
    QGraphicsView::hideEvent(event);
}

void BoardView::leaveEvent(QEvent*) {highlight(-1);}
void BoardView::wheelEvent(QWheelEvent* e)
{
    zoom(std::pow(1.15,e->angleDelta().y()/120.),e->position().toPoint());
    e->accept();
}
