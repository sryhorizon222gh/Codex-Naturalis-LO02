#include "boardview.hpp"
#include "cardart.hpp"
#include <QApplication>
#include <QGraphicsPixmapItem>
#include <QMouseEvent>
#include <QScrollBar>
#include <cmath>

using namespace canopy;
namespace {
constexpr double w=240, h=152;
QRectF bounds(Coord c) { return QRectF(-w/2,-h/2,w,h).translated(BoardView::center(c)); }
}

QPixmap cardImage(const Card& card, Side face)
{
    QPixmap pix(600,380);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    art::drawCard(painter,pix.rect(),card,face);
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

void BoardView::load(const Game& game,std::size_t seat,bool reset)
{
    scene()->clear();
    auto add=[&](Coord c,CardId id,Side side) {
        auto* item=scene()->addPixmap(cardImage(game.catalog().at(id),side));
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setScale(w/600.);
        item->setPos(bounds(c).topLeft());
        item->setToolTip(QString::fromStdString(game.catalog().at(id).name));
    };
    // Equal-Z scene items paint in insertion order. Map key order loses overlaps.
    for(const auto& event:game.events()) {
        if(auto e=std::get_if<CampPlaced>(&event);e && e->seat==seat) add({0,0},e->card,e->side);
        if(auto e=std::get_if<CardPlaced>(&event);e && e->seat==seat) add(e->where,e->card,e->side);
    }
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
    p->fillRect(area,QColor("#103e37"));
    p->setPen(QPen(QColor("#387065"),0));
    const int gap=transform().m11()<.4?120:30;
    for(int x=int(std::floor(area.left()/gap))*gap;x<area.right();x+=gap)
        for(int y=int(std::floor(area.top()/gap))*gap;y<area.bottom();y+=gap) p->drawPoint(x,y);
}

void BoardView::drawForeground(QPainter* p,const QRectF&)
{
    p->save();
    for(int i=0;i<int(moves.size());++i) {
        const auto box=bounds(moves[i].first).adjusted(3,3,-3,-3);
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
