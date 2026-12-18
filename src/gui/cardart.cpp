#include "cardart.hpp"
#include "assets.hpp"
#include <QPainterPath>
#include <QRandomGenerator>
#include <cmath>

namespace art {
namespace {
const QColor ivory("#fff4d4"), gold("#edc47b"), ink("#163a35");
const QColor colors[]{"#286446","#246588","#a24930","#695389","#845020","#942e42","#196760"};
const QColor skies[]{"#e2d98c","#9ed4df","#ffbc79","#f2c8a9"};

void text(QPainter& p,QRectF box,QString value,int size,QColor color,bool serif=false)
{
    QFont f(serif?"Georgia":"Microsoft YaHei UI");
    f.setPixelSize(size);
    f.setBold(true);
    while(size>10 && QFontMetricsF(f).horizontalAdvance(value)>box.width()) f.setPixelSize(--size);
    p.setFont(f);
    p.setPen(color);
    p.drawText(box,Qt::AlignCenter,value);
}

void mark(QPainter& p,QPointF pt,Symbol s,double scale=1)
{
    p.save();
    p.translate(pt);
    p.scale(scale,scale);
    p.setPen(QPen(gold,2));
    p.setBrush(s<Symbol::Blank?colors[int(s)]:ink);
    p.drawEllipse(QPoint(),25,25);
    p.setPen(QPen(ivory,2.8,Qt::SolidLine,Qt::RoundCap));
    p.setBrush(ivory);
    if(s<Symbol::Blank) {
        if(QPixmap icon=symbolIcon(s); !icon.isNull()) {
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(QRectF(-20,-20,40,40),icon,icon.rect());
        } else {
            text(p,{-20,-20,40,40},name(s).left(1),29,ivory);
        }
        p.restore();
        return;
    }
    QPainterPath path;
    switch(s) {
    case Symbol::Fern:
        p.rotate(28);
        p.drawLine(0,16,0,-16);
        for(int y=-9;y<=10;y+=6) for(int sign:{-1,1})
            p.drawLine(0,y+2,sign*(10-std::abs(y)/2),y-5);
        break;
    case Symbol::Rain:
        path.moveTo(0,-15);
        path.cubicTo(34,23,-34,23,0,-15);
        p.drawPath(path);
        p.setPen(QPen(colors[1],2)); p.drawArc(-7,-3,14,12,190*16,80*16);
        break;
    case Symbol::Clay:
        p.drawPolygon(QPolygon{{-15,10},{-3,-12},{3,2},{9,-6},{16,10}});
        break;
    case Symbol::Wind:
        for(int i=-1;i<=1;++i) {
            int x=i?4:11;
            p.drawLine(-15+i*2,i*8,x,i*8);
            p.drawArc(x-3,i*8-6,6,6,-90*16,220*16);
        }
        break;
    case Symbol::Track:
        p.drawEllipse(QPoint(0,6),8,6);
        for(int i=-1;i<=1;++i) p.drawEllipse(QPoint(i*9,-10+std::abs(i)*4),2,3);
        break;
    case Symbol::Sketch:
        p.rotate(38); p.drawRect(-3,-14,6,19);
        p.drawPolygon(QPolygon{{-3,10},{0,15},{3,10}});
        break;
    case Symbol::Call:
        p.drawPolygon(QPolygon{{-14,-3},{-5,-10},{-5,10},{-14,3}});
        for(int r:{9,16}) p.drawArc(-4-r,-r,2*r,2*r,-44*16,88*16);
        break;
    case Symbol::Closed:
        p.drawLine(-9,-9,9,9); p.drawLine(-9,9,9,-9); break;
    case Symbol::Blank:
        p.setBrush(Qt::NoBrush); p.drawEllipse(QPoint(),10,10); break;
    }
    p.restore();
}

void landscape(QPainter& p,int h,int seed)
{
    QRandomGenerator rnd(seed+830);
    QLinearGradient sky(0,0,0,300);
    sky.setColorAt(0,colors[h]); sky.setColorAt(.58,skies[h]); sky.setColorAt(1,ivory);
    p.fillRect(0,0,600,380,sky);
    int sun=165+rnd.bounded(265);
    p.setBrush(ivory); p.setPen(Qt::NoPen);
    p.drawEllipse(QPoint(sun,125),42,42);
    p.setBrush(Qt::NoBrush); p.setPen(QPen(QColor(255,248,207,155),1));
    for(int radius:{48,52,80}) p.drawEllipse(QPoint(sun,125),radius,radius);
    for(int i=0;i<45;++i) {
        int x=rnd.bounded(600),y=rnd.bounded(140);
        p.drawLine(x-2,y,x+2,y); p.drawLine(x,y-2,x,y+2);
    }
    // Each habitat has a different sky, visible even when a permanent icon is present.
    if(h==1) {
        p.setPen(QPen(QColor(223,249,255,135),1.6));
        for(int i=0;i<80;++i) {
            int x=rnd.bounded(600), y=rnd.bounded(175);
            p.drawLine(x,y,x-6,y+13);
        }
    } else if(h==3) {
        p.setPen(QPen(QColor(255,238,211,155),2));
        for(int i=0;i<9;++i) {
            int x=rnd.bounded(520),y=68+rnd.bounded(90);
            p.drawLine(x,y,x+42+rnd.bounded(76),y);
        }
    } else if(h==2) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(155,72,48,142));
        p.drawPolygon(QPolygon{{30,218},{160,92},{210,152},{344,75},{475,182},{501,115},{600,215}});
    }
    p.setPen(QPen(colors[h].darker(190),2.2,Qt::SolidLine,Qt::RoundCap));
    const int flock=sun<300?412:146;
    for(int i=0;i<4;++i) {
        int x=flock+22*i,y=96+rnd.bounded(36);
        QPainterPath bird(QPointF(x-9,y-4));
        bird.quadTo(x-3,y-4,x,y+2);
        bird.quadTo(x+4,y-5,x+9,y-4);
        p.drawPath(bird);
    }
    for(int layer=0;layer<4;++layer) {
        QColor c=colors[h].darker(105+layer*31);
        c.setAlpha(layer<2?125:230);
        QPolygonF ridge;
        double phase=rnd.bounded(60)/10.;
        for(int x=-10;x<=610;x+=5) {
            int y=150+layer*33+int(22*std::sin(x*.017+phase)+11*std::cos(x*.031+phase))+rnd.bounded(7);
            ridge << QPointF(x,y);
            if(layer>=2) {
                int size=9+rnd.bounded(29);
                p.setPen(Qt::NoPen); p.setBrush(c);
                p.drawPolygon(QPolygon{{x-6,y+5},{x,y-size},{x+6,y+5}});
            }
        }
        ridge << QPointF(610,390) << QPointF(-10,390);
        p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(ridge);
    }
    // Carved evergreen silhouettes frame a reflective inlet.
    p.setPen(Qt::NoPen);
    p.setBrush(colors[h].lighter(138));
    QPainterPath lake;
    lake.moveTo(180,244);
    lake.cubicTo(610,232,290,276,505,340);
    lake.lineTo(80,340); lake.cubicTo(420,260,355,268,180,244);
    p.drawPath(lake);
    p.setPen(QPen(QColor(255,236,186,145),2));
    for(int i=0;i<34;++i) {
        int x=304+rnd.bounded(63), y=247+rnd.bounded(53);
        p.drawLine(x,y,x+rnd.bounded(31),y);
    }
    for(int side:{-1,1}) for(int i=0;i<12;++i) {
        int x=300+side*(124+rnd.bounded(164)), y=278+rnd.bounded(65);
        int height=72+rnd.bounded(120);
        p.setBrush(colors[h].darker(230)); p.setPen(Qt::NoPen);
        p.drawRect(x-2,y-height,4,height+25);
        for(int j=0;j<10;++j) {
            int tip=y-height+j*height/12,w=8+j*3;
            p.drawPolygon(QPolygon{{x,tip},{x-w,tip+height/4},{x,tip+height/5},{x+w,tip+height/4}});
        }
    }
    p.fillRect(0,298,600,82,colors[h].darker(235));
    if(h==0) {
        for(int direction:{-1,1}) {
            p.save();
            p.translate(300+direction*222,298);
            p.rotate(-direction*31);
            p.setPen(QPen(QColor("#92b677"),1.4));
            p.drawLine(0,0,0,-121);
            for(int j=1;j<=12;++j) for(int sign:{-1,1}) {
                int y=-j*9,w=(16-j)*sign*2;
                QPainterPath leaf(QPointF(0,y));
                leaf.quadTo(w*.6,y-12,w,y-15);
                leaf.quadTo(w*.7,y-3,0,y);
                p.fillPath(leaf,QColor("#82aa72"));
            }
            p.restore();
        }
    }
}

void begin(QPainter& p,QRectF rect)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width()/600.,rect.height()/380.);
    QPainterPath outline;
    outline.addRoundedRect(QRectF(0,0,600,380),24,24);
    p.setClipPath(outline,Qt::IntersectClip);
}

void frame(QPainter& p,QColor edge)
{
    p.setBrush(Qt::NoBrush); p.setPen(QPen(edge,5));
    p.drawRoundedRect(QRectF(3,3,594,374),22,22);
    p.setPen(QPen(edge,1.5));
    p.drawRoundedRect(QRectF(11,11,578,358),16,16);
}
}

QString centers(const Face& f)
{
    QStringList values;
    for(auto s:f.centers()) if(s!=Symbol::Blank) values<<name(s);
    return values.isEmpty()?QString("无"):values.join("、");
}

QString name(Symbol s)
{
    static const QStringList kingdoms{"植物","动物","真菌","昆虫","羽毛笔","墨水瓶","手稿","空角","封闭"};
    return kingdoms.at(int(s));
}

QString reward(const Face& f)
{
    if(f.bonus==Bonus::Corners) return "每覆盖一角 2 分";
    if(f.bonus==Bonus::Evidence) return "每个"+name(f.evidence)+" 1 分";
    return QString("%1 分").arg(f.points);
}

QString needs(const Card&,const Face& f)
{
    QStringList costs;
    for(int i=0;i<4;++i) if(f.cost[i]) costs<<name(Symbol(i))+" × "+QString::number(f.cost[i]);
    return costs.empty()?QString("无资源门槛"):"需要 "+costs.join("    ");
}

void drawCard(QPainter& p,QRectF rect,const Card& card,Side side,std::bitset<4> covered)
{
    begin(p,rect);
    if(QPixmap pix=cardPixmap(card,side); !pix.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawPixmap(QRectF(0,0,600,380),pix,pix.rect());
        for(std::size_t i=0;i<4;++i) {
            if(!covered.test(i)) continue;
            const QPointF point(300+corners[i].x*251,190+corners[i].y*141);
            p.setPen(Qt::NoPen); p.setBrush(QColor(22,58,53,220)); p.drawEllipse(point,33,33);
            text(p,QRectF(point.x()-31,point.y()-15,62,30),"覆盖",17,ivory);
        }
        p.restore();
        return;
    }
    const auto& f=card.face(side);
    const bool back=side==Side::Back;
    landscape(p,int(card.habitat),back?int(card.habitat):card.id);
    if(back) p.fillRect(0,0,600,380,QColor(5,23,23,82));
    const auto edge=card.kind==Kind::Survey?gold:ivory;
    frame(p,edge);
    p.setPen(QPen(edge,1.5)); p.setBrush(ink);
    p.drawRoundedRect(QRectF(106,14,388,46),18,18);
    text(p,{115,15,370,42},reward(f),21,ivory);
    int n=0;
    for(auto s:f.centers()) if(s!=Symbol::Blank) ++n;
    int j=0;
    for(auto s:f.centers()) if(s!=Symbol::Blank)
        mark(p,{300.+(2*j++-n+1)*45,184},s,back?2.05:1.48);
    text(p,{90,301,420,34},QString::fromStdString(card.name),26,ivory,true);
    text(p,{90,335,420,28},needs(card,f),18,gold);
    for(std::size_t i=0;i<4;++i) {
        const QPointF point(300+corners[i].x*251,190+corners[i].y*141);
        if(covered.test(i)) {
            p.setPen(Qt::NoPen); p.setBrush(ink); p.drawEllipse(point,33,33);
            text(p,QRectF(point.x()-31,point.y()-15,62,30),"覆盖",17,ivory);
        } else mark(p,point,f.ports[i],1.26);
    }
    p.restore();
}

void drawGoal(QPainter& p,QRectF rect,const Goal& goal)
{
    begin(p,rect);
    if(QPixmap pix=goalPixmap(goal); !pix.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawPixmap(QRectF(0,0,600,380),pix,pix.rect());
        p.restore();
        return;
    }
    p.fillRect(0,0,600,380,ink);
    frame(p,gold);
    text(p,{20,22,560,51},QString::fromStdString(goal.name),34,ivory,true);
    text(p,{20,306,560,43},QString("每组  %1  分").arg(goal.points),24,gold);
    p.setPen(QPen(gold,1));
    for(int y:{80,300}) p.drawLine(60,y,540,y);
    if(goal.patterns.empty()) {
        int n=0;
        for(int v:goal.required) if(v) ++n;
        int i=0;
        for(int k=0;k<7;++k) if(goal.required[k]) {
            int x=300+(2*i++-n+1)*63;
            mark(p,{double(x),170},Symbol(k),1.6);
            text(p,QRectF(x-60,226,120,34),name(Symbol(k))+" × "+QString::number(goal.required[k]),20,ivory);
        }
    } else {
        const int n=int(goal.patterns.size());
        const double step=43;
        for(int i=0;i<n;++i) {
            const double column=540./n;
            const double x=30+(i+.5)*column;
            if(i) {
                p.setPen(QPen(QColor("#718a71"),1));
                p.drawLine(QPointF(x-column/2,99),QPointF(x-column/2,281));
            }
            text(p,QRectF(x-30,89,60,26),QString("0%1").arg(i+1),17,gold,true);
            QPointF center(x,205);
            if(std::abs(goal.patterns[i][1].first.y)==2)
                center.ry()-=goal.patterns[i][1].first.y*step/4;
            for(const auto& [pos,h]:goal.patterns[i]) {
                QPointF at=center+QPointF(pos.x*step,pos.y*step);
                p.setPen(QPen(gold,1)); p.setBrush(colors[int(h)]);
                p.drawRoundedRect(QRectF(at.x()-step*.56,at.y()-step*.46,step*1.12,step*.92),4,4);
                mark(p,at,h,step/65.);
            }
        }
    }
    p.restore();
}
}
