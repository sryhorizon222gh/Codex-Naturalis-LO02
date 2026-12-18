#include "table.hpp"
#include "cardart.hpp"
#include "effects.hpp"
#include <algorithm>
#include <QApplication>
#include <QBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QStackedWidget>
#include <QToolTip>

using namespace canopy;

QString Table::instructions()
{
    return "开局  ·  正式局先锁定起始牌正反面，再查看手牌、公共目标并二选一秘密目标。练习自动选背面和首个目标。\n\n"
           "放牌  ·  选手牌，按 F 翻面，点 ＋ 落子。至少斜接已有牌的一个可见角（新牌隐藏角可覆盖已有可见角）。○ 空角可接，× 封闭。旧角被盖后不再计数。黄金牌门槛看落子前的资源，不消耗。\n\n"
           "补牌  ·  点右侧明牌或暗抽一张。按 I 只看牌。拖动平移，滚轮缩放，空格适应。右键取消选牌。\n\n"
           "收尾  ·  任一方即时分达到 20 分或两个暗牌堆抽空后，打完当轮再每人各玩一轮。全轮无进展时可直接结束。\n\n"
           "胜负  ·  即时分加目标分。多人同分比目标分，仍同分并列。单人打平 Tybor 算对手赢。";
}

void Table::buildReader()
{
    auto make=[this](QWidget*& page){
        page=new QWidget;
        screens->addWidget(page);
        auto* box=new QVBoxLayout(page);
        box->setContentsMargins(36,12,36,12);
        return box;
    };
    auto back=[this](QVBoxLayout* box){
        auto* b=new QPushButton("返回对局    Esc");
        b->setObjectName("bright");
        box->addWidget(b);
        connect(b,&QPushButton::clicked,this,&Table::escape);
    };
    auto* help=make(manual);
    auto* text=new QLabel("Codex Naturalis     /     F11 全屏     ·     Esc 返回\n\n"+instructions());
    text->setStyleSheet("font-size:17px;padding:18px;background:#fffaf0;border-radius:10px;");
    text->setWordWrap(true);
    help->addWidget(text,1);
    back(help);

    auto* box=make(viewer);
    auto* row=new QHBoxLayout;
    box->addLayout(row);
    for(int i=0;i<7;++i) {
        auto* b=sources[i]=new QPushButton(QString(i<3?"手牌 %1":i<5?"资源 %1":"黄金 %1").arg(i<3?i+1:i<5?i-2:i-4));
        row->addWidget(b);
        b->setCheckable(true);
        b->setStyleSheet("QPushButton:checked {background:#175445;color:#fff6de;}");
        connect(b,&QPushButton::clicked,this,[this,i]{inspect(i);});
    }
    enlarged=new QLabel;
    enlarged->setAlignment(Qt::AlignCenter);
    box->addWidget(enlarged,1);
    legend=new QLabel;
    legend->setAlignment(Qt::AlignCenter);
    legend->setStyleSheet("font-size:16px;");
    box->addWidget(legend);
    back(box);

    hoverCard=new QLabel(view->viewport());
    hoverCard->setAttribute(Qt::WA_TransparentForMouseEvents);
    hoverCard->hide();
    auto* key=new QShortcut(QKeySequence(Qt::Key_I),screens->widget(0));
    key->setContext(Qt::WidgetWithChildrenShortcut);
    key->setAutoRepeat(false);
    connect(key,&QShortcut::activated,inspectButton,&QPushButton::click);
    connect(screens,&QStackedWidget::currentChanged,this,[this]{dismissPreview();});
    qApp->installEventFilter(this);
}

void Table::dismissPreview()
{
    hoverCard->hide();
    hoverCard->clear();
    QToolTip::hideText();
    for(auto* w:QApplication::topLevelWidgets())
        if(w->windowType()==Qt::ToolTip) w->hide();
}

bool Table::eventFilter(QObject* obj,QEvent* event)
{
    auto* widget=qobject_cast<QWidget*>(obj);
    if(!widget || !isAncestorOf(widget)) return false;
    const auto type=event->type();
    if(type==QEvent::Hide && downButton==widget) {
        downButton->setDown(false);
        downButton=nullptr;
    }
    if(type==QEvent::Resize && widget==finishPage && confetti && confetti->isVisible()) {
        confetti->setGeometry(finishPage->rect());
    }
    if(type==QEvent::MouseButtonDblClick) return true;
    // QPushButton normally re-arms when a drag returns inside its bounds.
    if(type==QEvent::MouseButtonPress) {
        downButton=qobject_cast<QPushButton*>(widget);
        downAt=static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
        moved=false;
    } else if(downButton==widget && type==QEvent::MouseMove) {
        auto* mouse=static_cast<QMouseEvent*>(event);
        if((mouse->globalPosition().toPoint()-downAt).manhattanLength()>=QApplication::startDragDistance())
            moved=true;
    } else if(downButton==widget && type==QEvent::MouseButtonRelease) {
        if(moved) downButton->setDown(false);
        downButton=nullptr;
        if(moved) return true;
    }
    if((type==QEvent::KeyPress || type==QEvent::KeyRelease) && static_cast<QKeyEvent*>(event)->isAutoRepeat()) return true;
    if(!game || screens->currentIndex()!=0) return false;
    if(type==QEvent::Leave || type==QEvent::MouseButtonPress) {
        if(hoverCard->isVisible()) dismissPreview();
    }
    if(type!=QEvent::Enter || QApplication::mouseButtons()!=Qt::NoButton) return false;
    auto* b=qobject_cast<QPushButton*>(obj);
    if(!b || b->icon().isNull() || b==market[2] || b==market[5]) return false;
    if(std::find(hand.begin(),hand.end(),b)==hand.end() &&
       std::find(market.begin(),market.end(),b)==market.end()) return false;
    auto area=view->viewport()->rect();
    auto pix=b->icon().pixmap(600,380).scaled(area.size().boundedTo({480,304}),Qt::KeepAspectRatio,Qt::SmoothTransformation);
    hoverCard->setPixmap(pix);
    hoverCard->resize(pix.size());
    hoverCard->move(area.center()-hoverCard->rect().center());
    hoverCard->show();
    return false;
}

void Table::guide()
{
    prior=screens->currentWidget();
    screens->setCurrentWidget(manual);
}

void Table::inspect(int index)
{
    if(!game || (screens->currentIndex()!=0 && screens->currentWidget()!=opening && screens->currentWidget()!=viewer)) return;
    if(screens->currentWidget()==opening && camps[0]->isEnabled()) return;
    const auto& cards=game->activePlayer().hand;
    std::array<std::optional<CardId>,7> ids{};
    for(int i=0;i<7;++i) {
        if(i<3) {if(i<int(cards.size())) ids[i]=cards[i];}
        else ids[i]=game->market().visible(drawSources[i<5?i-3:i-2]);
        sources[i]->setEnabled(ids[i].has_value());
        sources[i]->setChecked(false);
    }
    if(index<0) {
        index=0;
        while(index<7 && !ids[index]) ++index;
    }
    if(index>=7 || !ids[index]) return;
    sources[index]->setChecked(true);
    const auto& card=game->catalog().at(*ids[index]);
    const auto face=index==selected?side:Side::Front;
    const auto& f=card.face(face);
    enlarged->setPixmap(cardImage(card,face));
    legend->setText(QString("%1  ·  %2面    |    王国 %3    |    中心 %4\n左上 %5    右上 %6    右下 %7    左下 %8\n%9")
        .arg(QString::fromStdString(card.name),face==Side::Front?"正":"背",card.kind==Kind::Base?QString("无"):art::name(card.habitat),
             art::centers(f),art::name(f.ports[0]),art::name(f.ports[1]),
             art::name(f.ports[2]),art::name(f.ports[3]),art::needs(card,f)+"    ·    "+art::reward(f)));
    if(screens->currentWidget()!=viewer) prior=screens->currentWidget();
    screens->setCurrentWidget(viewer);
}

bool Table::allowClose()
{
    if(!game || game->phase()==Phase::Finished) return true;
    dismissPreview();
    QMessageBox prompt(QMessageBox::Question,"放弃当前对局？","本局进度不会保存。确定放弃吗？",QMessageBox::NoButton,this);
    auto* cancel=prompt.addButton("继续本局",QMessageBox::RejectRole);
    auto* abandon=prompt.addButton("放弃对局",QMessageBox::DestructiveRole);
    prompt.setDefaultButton(cancel);
    prompt.setEscapeButton(cancel);
    prompt.exec();
    return prompt.clickedButton()==abandon;
}

void Table::replay()
{
    if(!game || !game->result()) return;
    std::vector<std::string> names;
    auto n=game->rival()?std::size_t(1):game->result()->rows.size();
    for(std::size_t i=0;i<n;++i) names.push_back(game->playerAt(i).name);
    auto seed=QRandomGenerator::global()->generate();
    if(seed==currentSeed) ++seed;
    start(std::make_unique<Game>(names,seed,game->rules()),quickStart,seed);
}