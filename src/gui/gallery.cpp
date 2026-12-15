#include "gallery.hpp"
#include "cardart.hpp"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

using namespace canopy;

class Canvas final : public QWidget {
public:
    const Card* card=nullptr;
    const Goal* goal=nullptr;
    Side side=Side::Front;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const double w=std::min({double(width()-16), (height()-12)*600./380., 850.});
        const double h=w*380/600;
        const QRectF rect((width()-w)/2,(height()-h)/2,w,h);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(53,37,2,42));
        p.drawRoundedRect(rect.translated(0,5),w/25,w/25);
        if(card) art::drawCard(p,rect,*card,side);
        if(goal) art::drawGoal(p,rect,*goal);
    }
};

Gallery::Gallery(QWidget* parent):QWidget(parent)
{
    setObjectName("galleryPage");
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(R"(
        #galleryPage {background:#f7f1e0;}
        #archive QScrollBar:vertical {width:7px;background:#123f35;}
        #archive QScrollBar::handle:vertical {background:#759989;min-height:30px;border-radius:3px;}
        #archive QScrollBar::add-line:vertical,#archive QScrollBar::sub-line:vertical {height:0;}
        #archive QScrollBar::add-page:vertical,#archive QScrollBar::sub-page:vertical {background:transparent;}
        #archive {background:#123f35;}
        #archive QLabel {color:#efd59b; font:bold 16px "Microsoft YaHei UI";}
        #archive QPushButton {background:#245446;color:#fff1d3;border:1px solid #71947d;}
        #archive QPushButton:hover {background:#366951;}
        QListWidget {background:transparent;border:none;color:#f4edd8;font:16px Georgia;outline:0;}
        QListWidget::item {padding:9px 6px;border-radius:4px;}
        QListWidget::item:hover {background:#245446;}
        QListWidget::item:selected {background:#efd59b;color:#163a35;}
        QPushButton {text-align:center;padding:5px 12px;}
        QPushButton#flip {background:#174f40;color:#fff4d4;}
        QPushButton#flip:hover {background:#286a55;}
        QLabel#legend {font-size:14px;color:#3a5849;}
    )");
    auto* root=new QHBoxLayout(this);
    root->setContentsMargins(0,0,0,0);
    root->setSpacing(0);
    auto* panel=new QWidget;
    panel->setObjectName("archive");
    panel->setFixedWidth(263);
    root->addWidget(panel);
    auto* filters=new QVBoxLayout(panel);
    filters->setContentsMargins(18,22,18,20);
    filters->setSpacing(11);
    back=new QPushButton("←   返回主菜单");
    filters->addWidget(back);
    filters->addWidget(new QLabel("卡牌图鉴   /   INDEX"));
    auto filter=[&](QStringList choices){
        auto* box=new QComboBox;
        box->addItems(choices);
        filters->addWidget(box);
        return box;
    };
    deck=filter({"Original   ·   86 张","Atlas   ·   102 张","基础   ·   102 张"});
    mode=filter({"多人规则","单人规则"});
    category=filter({"营地    Camp","野外牌    Field","调查牌    Survey","目标牌    Goals"});
    list=new QListWidget;
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    filters->addWidget(list,1);

    auto* pane=new QVBoxLayout;
    pane->setContentsMargins(30,24,30,24);
    pane->setSpacing(10);
    root->addLayout(pane,1);
    caption=new QLabel;
    caption->setAlignment(Qt::AlignCenter);
    caption->setObjectName("kicker");
    pane->addWidget(caption);
    canvas=new Canvas;
    canvas->setMinimumSize(300,205);
    pane->addWidget(canvas,1);
    detail=new QLabel;
    detail->setAlignment(Qt::AlignCenter);
    detail->setWordWrap(true);
    detail->setMinimumHeight(68);
    pane->addWidget(detail);
    legend=new QLabel("四角从左上顺时针读取   ·   ○ 空角可覆盖   ·   × 封闭角不可覆盖");
    legend->setObjectName("legend");
    legend->setAlignment(Qt::AlignCenter);
    legend->setWordWrap(true);
    pane->addWidget(legend);
    auto* controls=new QHBoxLayout;
    pane->addLayout(controls);
    auto* prev=new QPushButton("←   上一张");
    flip=new QPushButton("翻面");
    flip->setObjectName("flip");
    auto* next=new QPushButton("下一张   →");
    for(auto* b:{prev,flip,next}) controls->addWidget(b,1);
    for(auto* c:{category,mode,deck}) connect(c,&QComboBox::currentIndexChanged,this,&Gallery::rebuild);
    connect(list,&QListWidget::currentRowChanged,this,[this]{reversed=false;refresh();});
    connect(prev,&QPushButton::clicked,this,[this]{step(-1);});
    connect(next,&QPushButton::clicked,this,[this]{step(1);});
    connect(flip,&QPushButton::clicked,this,[this]{reversed=!reversed;refresh();});
    auto shortcut=[&](Qt::Key k,QPushButton* button){
        auto* key=new QShortcut(QKeySequence(k),this);
        key->setContext(Qt::WidgetWithChildrenShortcut);
        connect(key,&QShortcut::activated,button,&QPushButton::click);
    };
    shortcut(Qt::Key_Left,prev);
    shortcut(Qt::Key_Right,next);
    shortcut(Qt::Key_F,flip);
    deck->setCurrentIndex(2);
    rebuild();
}

void Gallery::step(int delta)
{
    list->setCurrentRow((list->currentRow()+delta+list->count())%list->count());
}

void Gallery::rebuild()
{
    const bool atlas=deck->currentIndex(),solo=mode->currentIndex();
    const int old=list->currentRow();
    canvas->card=nullptr;
    canvas->goal=nullptr;
    list->clear();
    bool base=deck->currentIndex()==2;
    catalog=base?baseCatalog():makeCatalog(atlas,solo);
    mode->setVisible(!base);
    category->setItemText(1,base?"资源牌":"野外牌    Field");
    category->setItemText(2,base?"黄金牌":"调查牌    Survey");
    if(category->currentIndex()==3) {
        for(const auto& g:(base?baseGoals():goals(atlas,solo))) list->addItem(QString::fromStdString(g.name));
    } else {
        for(auto id:catalog.ids(static_cast<Kind>(category->currentIndex()))) {
            auto* row=new QListWidgetItem(QString::fromStdString(catalog.at(id).name),list);
            row->setData(Qt::UserRole,id);
            row->setToolTip(row->text());
        }
    }
    list->setCurrentRow(mode==sender()?std::max(0,old):0);
}

void Gallery::refresh()
{
    const int row=list->currentRow();
    if(row<0) return;
    const bool task=category->currentIndex()==3;
    flip->setVisible(!task);
    legend->setVisible(!task);
    QString tag;
    if(task) {
        const auto& g=(deck->currentIndex()==2?baseGoals():goals(deck->currentIndex(),mode->currentIndex())).at(row);
        canvas->goal=&g;
        canvas->card=nullptr;
        tag="OBJECTIVE";
        detail->setText(g.base && !g.patterns.empty()?QString("按图示方向和王国排列，不可镜像。起始牌不参与。"):g.patterns.empty() ?
            "按终局可见符号计分，每凑齐图示数量算一组。\n同一目标内，每个符号只能使用一次。" :
            QString("按固有生境匹配，图中列出全部 %1 种方向。每张牌在该目标内仅用一次。\n绿色为蕨叶，蓝色为雨水，赭色为岩土，紫色为风。").arg(g.patterns.size()));
    } else {
        const auto& c=catalog.at(list->currentItem()->data(Qt::UserRole).toInt());
        canvas->goal=nullptr;
        canvas->card=&c;
        canvas->side=reversed?Side::Back:Side::Front;
        const auto& f=c.face(canvas->side);
        flip->setText(reversed?"看正面   F":"看背面   F");
        tag=QString("NO. %1    /    %2").arg(c.id,3,10,QChar('0')).arg(reversed?"BACK":"FRONT");
        QStringList symbols;
        for(auto v:f.ports) symbols << art::name(v,f.base);
        detail->setText(QString("生境  %1   ·   中心  %2\n四角    %3")
            .arg(c.base() && c.kind==Kind::Base?QString("无"):art::name(c.habitat,f.base),art::centers(f),symbols.join("   /   ")));
    }
    caption->setText(QString("%1     ·     %2 / %3").arg(tag).arg(row+1).arg(list->count()));
    canvas->update();
}

bool Gallery::check(const QString& snapshots)
{
    auto capture=[&](QString name) {
        QApplication::processEvents();
        return snapshots.isEmpty() || grab().scaledToWidth(820,Qt::SmoothTransformation)
            .save(QDir(snapshots).filePath(name+".png"));
    };
    int images=0;
    for(int a:{0,1}) for(int s:{0,1}) {
        deck->setCurrentIndex(a);
        mode->setCurrentIndex(s);
        for(int type=0;type<4;++type) {
            category->setCurrentIndex(type);
            const int expected[4]={a?6:4,a?40:48,a?40:24,a?16:10};
            if(list->count()!=expected[type]) return false;
            for(int i=0;i<list->count();++i) {
                list->setCurrentRow(i);
                if(canvas->goal) {
                    if(canvas->goal!=&goals(a,s).at(i) || flip->isVisible()) return false;
                    if(a && !s && i==9 && !capture("patterns")) return false;
                    if(!a && !s && i==2 && !capture("multiplayer")) return false;
                    if(a && s && i==2 && !capture("symbols")) return false;
                } else {
                    if(!canvas->card || canvas->side!=Side::Front) return false;
                    if(a && s && canvas->card->id==74 && !capture("summitSolo")) return false;
                    if(a && !s && canvas->card->id==74 && !capture("summit")) return false;
                    if(!a && !s && i==2 && type==2 && !capture("survey")) return false;
                    const auto front=canvas->grab().toImage();
                    flip->click();
                    if(canvas->side!=Side::Back || canvas->grab().toImage()==front) return false;
                    if(a && !s && i==11 && type==1 && !capture("reverse")) return false;
                    ++images;
                }
                if(canvas->grab().isNull()) return false;
                ++images;
            }
            step(1);
            if(list->currentRow()!=0) return false;
        }
    }
    deck->setCurrentIndex(2);
    category->setCurrentIndex(0);
    list->setCurrentRow(4);
    if(!canvas->card || canvas->card->id!=85 || !capture("base-starter")) return false;
    category->setCurrentIndex(3);
    list->setCurrentRow(6);
    if(canvas->goal!=&baseGoals()[6] || !capture("base-pattern")) return false;
    deck->setCurrentIndex(1);
    window()->resize(860,600);
    mode->setCurrentIndex(0);
    list->setCurrentRow(9);
    if(!capture("small") || window()->size()!=QSize(860,600)) return false;
    category->setCurrentIndex(2);
    list->setCurrentRow(20);
    return images==700 && capture("smallCard") && window()->size()==QSize(860,600);
}
