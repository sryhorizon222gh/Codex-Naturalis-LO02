#include "window.hpp"
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace {
void fern(QPainter& p, int x, int y, int angle, QColor fill)
{
    p.save();
    p.translate(x,y);
    p.rotate(angle);
    p.setPen(QPen(fill.lighter(130),1.2));
    p.drawLine(0,0,0,-250);
    for (int i=0;i<16;++i) {
        const double length = (17-i)*3.5;
        for (int sign : {-1,1}) {
            p.save();
            p.translate(0,-30-i*13);
            p.scale(sign,1);
            QPainterPath leaf;
            leaf.cubicTo(7,-14,length*.7,-13,length,-length*.65-8);
            leaf.cubicTo(length*.8,-6,14,-2,0,0);
            p.fillPath(leaf,fill);
            p.restore();
        }
    }
    p.restore();
}

void wing(QPainter& p)
{
    p.setPen(QPen(QColor("#ecd090"),1.5));
    QPainterPath lower;
    lower.moveTo(5,0);
    lower.cubicTo(165,-45,117,129,56,78);
    lower.cubicTo(38,67,42,116,59,141);
    lower.cubicTo(25,121,5,41,5,0);
    p.setBrush(QColor("#549887"));
    p.drawPath(lower);
    QPainterPath upper;
    upper.moveTo(0,0);
    upper.cubicTo(50,-107,147,-50,179,-91);
    upper.cubicTo(158,3,97,49,13,13);
    upper.closeSubpath();
    p.setBrush(QColor("#8bb99a"));
    p.drawPath(upper);
    p.setPen(QPen(QColor("#236458"),1.4));
    for (auto end : {QPoint(167,-65),{145,-25},{118,3},{90,17},{66,76},{93,59},{38,60}}) {
        QPainterPath vein(QPointF(6,0));
        vein.quadTo(end.x()*.45,end.y()*.9-14,end.x(),end.y());
        p.drawPath(vein);
    }
    for (auto point : {QPoint(91,-22),{59,44}}) {
        p.setPen(QPen(QColor("#f9de9e"),3));
        p.setBrush(QColor("#174237"));
        p.drawEllipse(point,15,15);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#d8944c"));
        p.drawEllipse(point,9,9);
        p.setBrush(QColor("#fff4cd"));
        p.drawEllipse(point+QPoint(2,-3),4,4);
    }
    p.setPen(QPen(QColor("#f1d89b"),1.6));
    QPainterPath antenna(QPointF(0,-14));
    antenna.quadTo(3,-48,34,-65);
    p.drawPath(antenna);
    p.drawEllipse(QPoint(34,-65),2,2);
}
}

void Cover::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QRadialGradient light(rect().center(),height()*.82);
    light.setColorAt(0,QColor("#1c5546"));
    light.setColorAt(1,QColor("#072823"));
    p.fillRect(rect(),light);
    p.translate(width()/2.,height()/2.);
    const auto scale = std::min(width()/540.,height()/710.);
    p.scale(scale,scale);
    const double x=width()/scale/2., y=height()/scale/2.;
    for (int side : {-1,1}) {
        p.save();
        p.scale(side,1);
        fern(p, int(x)-15, int(y)+35,-23,QColor("#296655"));
        fern(p, int(x)-92, int(y)+46,-54,QColor("#1f5144"));
        fern(p, int(x)+18, -int(y)+121,-48,QColor("#275a4b"));
        p.restore();
    }
    p.setPen(QPen(QColor("#b59c63"),1));
    p.drawRect(QRectF(-x+20,-y+20,2*x-40,2*y-40));
    auto text = [&](int top,QString value,int size,int spacing,QColor ink) {
        QFont f("Georgia");
        f.setPixelSize(size);
        f.setLetterSpacing(QFont::AbsoluteSpacing,spacing);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRect(-260,top,520,88),Qt::AlignCenter,value);
    };
    text(-332,"FIELD   NOTES     /     VOL.  I",13,3,QColor("#e6c887"));
    text(-271,"Canopy",74,1,QColor("#fff4d6"));
    text(-203,"Transects",61,1,QColor("#fff4d6"));
    text(242,"BOTANICAL    SURVEY",12,4,QColor("#edcf92"));
    p.translate(0,77);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#aa9763"),1));
    for (int r : {146,162,167}) p.drawEllipse(QPoint(),r,r);
    for(int i=0;i<72;++i) {
        p.drawLine(0,150,0,i%6?153:160);
        if(i%18==0) p.drawLine(0,167,0,183);
        p.rotate(5);
    }
    for(int side : {-1,1}) {
        p.save(); p.scale(side,1); wing(p); p.restore();
    }
    p.setBrush(QColor("#edc880"));
    p.drawEllipse(QPoint(0,17),8,40);
    p.drawEllipse(QPoint(0,-18),9,9);
}
