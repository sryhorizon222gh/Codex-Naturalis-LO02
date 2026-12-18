#include "window.hpp"
#include "assets.hpp"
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
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QPixmap bg = art::uiPixmap(QStringLiteral("background.jpg"));
    const QPixmap logo = art::uiPixmap(QStringLiteral("logo.png"));
    if (!bg.isNull() && !logo.isNull()) {
        const QPixmap scaled = bg.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawPixmap(rect(), scaled,
                     QRect((scaled.width() - width()) / 2, (scaled.height() - height()) / 2, width(), height()));
        QRadialGradient vignette(rect().center(), std::max(width(), height()) * 0.72);
        vignette.setColorAt(0.0, QColor(12, 42, 34, 105));
        vignette.setColorAt(1.0, QColor(5, 19, 16, 225));
        p.fillRect(rect(), vignette);
        p.setPen(QPen(QColor(218, 185, 115, 175), 1.5));
        p.drawRect(rect().adjusted(18, 18, -18, -18));
        p.setPen(QPen(QColor(218, 185, 115, 85), 1));
        p.drawRect(rect().adjusted(25, 25, -25, -25));

        const double s = std::min(width() / 560.0, height() / 700.0);
        const QSizeF logoSize = QSizeF(logo.size()).scaled(430 * s, 210 * s, Qt::KeepAspectRatio);
        p.drawPixmap(QRectF((width() - logoSize.width()) * 0.5, height() * 0.14, logoSize.width(), logoSize.height()),
                     logo, logo.rect());

        // Showcase 3 fanned official cards.
        const QPointF fanCenter(width() * 0.5, height() * 0.64);
        const double cw = 215 * s, ch = 143 * s;
        const char* samples[]{"card1Front.jpg", "card81Front.jpg", "card41Front.jpg"};
        const double angles[]{-17.0, 0.0, 17.0};
        const double dx[]{-92 * s, 0.0, 92 * s};
        const double dy[]{14 * s, -12 * s, 14 * s};
        for (int i = 0; i < 3; ++i) {
            QPixmap card(QStringLiteral(":/assets/cards/%1").arg(samples[i]));
            if (card.isNull()) continue;
            p.save();
            p.translate(fanCenter.x() + dx[i], fanCenter.y() + dy[i]);
            p.rotate(angles[i]);
            QRectF r(-cw * 0.5, -ch * 0.5, cw, ch);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 110));
            p.drawRoundedRect(r.translated(4 * s, 8 * s), 10 * s, 10 * s);
            QPainterPath clip;
            clip.addRoundedRect(r, 9 * s, 9 * s);
            p.setClipPath(clip);
            p.drawPixmap(r, card, card.rect());
            p.setClipping(false);
            p.setPen(QPen(QColor("#e3be74"), 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, 9 * s, 9 * s);
            p.restore();
        }

        QFont f("Georgia");
        f.setPixelSize(std::max(11, int(12 * s)));
        f.setLetterSpacing(QFont::AbsoluteSpacing, 3);
        p.setFont(f);
        p.setPen(QColor("#ebd092"));
        p.drawText(QRectF(0, height() * 0.87, width(), 30), Qt::AlignCenter, "CODEX NATURALIS   ·   V2.0");
        return;
    }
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
    text(-332,"CODEX NATURALIS",13,3,QColor("#e6c887"));
    text(-271,"Codex",74,1,QColor("#fff4d6"));
    text(-203,"Naturalis",61,1,QColor("#fff4d6"));
    text(242,"V2.0",12,4,QColor("#edcf92"));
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
