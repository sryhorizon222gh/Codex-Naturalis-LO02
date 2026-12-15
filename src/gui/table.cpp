#include "table.hpp"
#include "cardart.hpp"
#include <algorithm>
#include <QApplication>
#include <QDir>
#include <QLabel>
#include <QMouseEvent>
#include <QMessageBox>
#include <QTimer>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QToolTip>
#include <QVBoxLayout>

using namespace canopy;
namespace {
QPushButton* button(QString title, QLayout* layout)
{
    auto* b=new QPushButton(title);
    b->setCursor(Qt::PointingHandCursor);
    layout->addWidget(b);
    return b;
}

QLabel* label(QLayout* layout,QString title={})
{
    auto* l=new QLabel(title);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    layout->addWidget(l);
    return l;
}

QString playerName(const std::string& name)
{
    return QString::fromStdString(name);
}

void thumbnail(QPushButton* b,const Card& card,Side face)
{
    const auto& f=card.face(face);
    b->setText({});
    b->setIcon(QIcon(cardImage(card,face)));
    b->setAccessibleName(QString::fromStdString(card.name));
    QStringList ports;
    for(auto s:f.ports) ports<<art::name(s,f.base);
    b->setAccessibleDescription(QString::fromStdString(card.name)+"\n"+art::reward(f)+"  ·  "+art::needs(card,f)
                  +"\n"+ports.join(" / ")+(f.center==Symbol::Blank?"":"\n中心  "+art::centers(f)));
}
}

Table::Table()
{
    setStyleSheet(R"(
        QStackedWidget {background:#f7f1e0;}
        QLabel {font-size:14px;}
        QLabel#bar {font-size:16px;font-weight:bold;}
        QLabel#hint {color:#174c3e;font-size:15px;}
        QLabel#section {font-size:16px;color:#785129;font-weight:bold;}
        QPushButton {padding:2px 8px;min-height:28px;text-align:center;font-size:14px;}
        QPushButton:disabled {color:#978c73;background:#ece6d4;}
        QPushButton#tile {padding:3px;border:2px solid transparent;background:transparent;}
        QPushButton#tile:enabled:hover {border-color:#3a765d;background:#efe3c0;}
        QPushButton#tile:checked {border-color:#bf802a;background:#f5dc97;}
        QPushButton#bright {background:#174f40;color:#fff5dc;padding:7px 15px;}
        QPushButton#bright:hover {background:#327158;}
    )");
    auto* outer=new QVBoxLayout(this);
    outer->setContentsMargins(0,0,0,0);
    screens=new QStackedWidget;
    outer->addWidget(screens);
    auto* table=new QWidget;
    screens->addWidget(table);
    auto* full=new QVBoxLayout(table);
    full->setContentsMargins(14,10,14,10);
    auto* top=new QHBoxLayout;
    full->addLayout(top);
    connect(button("Ⅱ  暂停",top),&QPushButton::clicked,this,[this]{pause("对局暂停");});
    status=label(top);
    top->setStretch(1,1);
    status->setObjectName("bar");
    status->setMinimumHeight(44);
    status->setAlignment(Qt::AlignCenter);
    helpButton=button("指南",top);
    connect(helpButton,&QPushButton::clicked,this,&Table::guide);
    inspectButton=button("看牌  I",top);
    connect(inspectButton,&QPushButton::clicked,this,[this]{inspect(selected);});
    standings=button("实时排行",top);
    connect(standings,&QPushButton::clicked,this,&Table::showStandings);
    auto* minus=button("−",top);
    minus->setFixedWidth(36);
    zoomLabel=label(top);
    zoomLabel->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Preferred);
    zoomLabel->setFixedWidth(52);
    zoomLabel->setAlignment(Qt::AlignCenter);
    auto* plus=button("＋",top);
    plus->setFixedWidth(36);
    fitButton=button("适应全局",top);
    auto* main=new QHBoxLayout;
    full->addLayout(main,1);
    auto* left=new QVBoxLayout;
    main->addLayout(left,1);
    view=new BoardView;
    left->addWidget(view,1);
    view->zoomed=[this](int k){zoomLabel->setText(QString::number(k)+"%");};
    view->hover=[this](const Placement* p){info(p);};
    view->commit=[this](Coord c){place(c);};
    view->cancel=[this]{if(selected>=0) choose(-1,Side::Front);};
    connect(fitButton,&QPushButton::clicked,view,&BoardView::fit);
    connect(minus,&QPushButton::clicked,this,[this]{view->zoom(.83,view->viewport()->rect().center());});
    connect(plus,&QPushButton::clicked,this,[this]{view->zoom(1.2,view->viewport()->rect().center());});
    hint=label(left);
    hint->setObjectName("hint");
    hint->setFixedHeight(48);
    hint->setAlignment(Qt::AlignCenter);
    auto* rack=new QHBoxLayout;
    rack->setSpacing(3);
    left->addLayout(rack);
    for(int i=0;i<3;++i) {
        auto* b=hand[i]=button("",rack);
        b->setObjectName("tile");
        b->setCheckable(true);
        b->setIconSize({146,92});
        b->setStyleSheet("min-height:92px;max-height:92px;");
        b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        b->setMinimumWidth(0);
        connect(b,&QPushButton::clicked,this,[this,i]{choose(i==selected?-1:i,Side::Front);});
    }
    auto* actions=new QVBoxLayout;
    rack->addLayout(actions);
    flip=button("翻面  F",actions);
    rest=button("休整",actions);
    flip->setFixedWidth(84);
    rest->setFixedWidth(84);
    connect(flip,&QPushButton::clicked,this,[this]{
        choose(selected,side==Side::Front?Side::Back:Side::Front);
    });
    connect(rest,&QPushButton::clicked,this,[this]{
        if(game->rest(game->actor())) {feedback="本回合休整";advance();}
    });
    for(auto [key,b]:{std::pair{Qt::Key_F,flip},std::pair{Qt::Key_Space,fitButton}}) {
        auto* shortcut=new QShortcut(QKeySequence(key),table);
        shortcut->setAutoRepeat(false);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut,&QShortcut::activated,b,&QPushButton::click);
    }

    auto* sidebar=new QWidget;
    sidebar->setFixedWidth(267);
    main->addWidget(sidebar);
    auto* right=new QVBoxLayout(sidebar);
    right->setContentsMargins(10,4,2,2);
    right->setSpacing(6);
    label(right,"可见资源")->setObjectName("section");
    resources=label(right);
    resources->setMinimumHeight(44);
    progress=button("目标进度    →",right);
    connect(progress,&QPushButton::clicked,this,[this]{screens->setCurrentWidget(goalsPage);});
    targets=label(right);
    targets->setMinimumHeight(64);
    right->addStretch();
    marketTitle=label(right,"公共牌区");
    marketTitle->setObjectName("section");
    for(int kind=0;kind<2;++kind) {
        auto* header=new QHBoxLayout;
        right->addLayout(header);
        marketLabels[kind]=label(header,kind?"调查牌":"野外牌");
        auto* row=new QHBoxLayout;
        right->addLayout(row);
        for(int j=0;j<3;++j) {
            int i=kind*3+j;
            auto* b=market[i]=button("",j==2?header:row);
            b->setCheckable(true);
            if(j!=2) {
                b->setObjectName("tile");
                b->setIconSize({109,69});
            }
            connect(b,&QPushButton::clicked,this,[this,i]{draw(i);});
        }
    }
    auto* curtain=new QWidget;
    screens->addWidget(curtain);
    auto* center=new QVBoxLayout(curtain);
    center->setContentsMargins(80,28,80,28);
    center->addStretch();
    cover=label(center);
    cover->setStyleSheet("font-size:21px;font-weight:bold;");
    cover->setAlignment(Qt::AlignCenter);
    center->addSpacing(22);
    resume=button("继续",center);
    resume->setObjectName("bright");
    connect(resume,&QPushButton::clicked,this,[this]{
        if(openingPaused) {
            openingPaused=false;
            screens->setCurrentWidget(opening);
        } else if(game->phase()==Phase::Setup) showOpening();
        else showBoard(true);
    });
    exitGame=button("结束对局并返回主菜单",center);
    connect(exitGame,&QPushButton::clicked,this,[this]{
        if(!allowClose()) return;
        view->select(nullptr,Side::Front,{});
        view->scene()->clear();
        game.reset();
        home();
    });
    center->addStretch();
    buildPages();
    buildReader();
}

void Table::start(std::unique_ptr<Game> pending,bool practice,unsigned seed)
{
    dismissPreview();
    quickStart=practice;
    currentSeed=seed;
    view->select(nullptr,Side::Front,{});
    view->scene()->clear();
    observer->scene()->clear();
    selected=-1;
    side=Side::Front;
    campChoice=goalChoice=-1;
    openingPaused=false;
    game=std::move(pending);
    feedback.clear();
    if(!practice) {
        if(game->rival()) showOpening();
        else pause("开局准备   /   请交给  "+QString::number(game->actor()+1)+" 号  "+playerName(game->activePlayer().name)+"\n请其他玩家移开视线");
        return;
    }
    while(game->phase()==Phase::Setup) game->setup(game->actor(),Side::Back,0);
    if(game->rival()) showBoard(true);
    else pause("先手  ·  "+QString::number(game->actor()+1)+" 号  "+playerName(game->activePlayer().name)+"\n请其他玩家移开视线");
}

void Table::pause(QString title)
{
    view->select(nullptr,Side::Front,{});
    selected=-1;
    dismissPreview();
    screens->setCurrentIndex(1);
    cover->setText(title);
    resume->setVisible(game->phase()!=Phase::Finished);
    resume->setFocus();
}

void Table::escape()
{
    auto* page=screens->currentWidget();
    if(page==manual || page==viewer) {
        screens->setCurrentWidget(prior);
        enlarged->clear();
        legend->clear();
        return;
    }
    if(page==overview || page==goalsPage) {screens->setCurrentIndex(0);return;}
    if(page==opening) {openingPaused=true;pause("开局暂停");return;}
    if(page==finishPage || screens->currentIndex()==1) return;
    if(selected>=0) choose(-1,Side::Front);
    else pause("对局暂停");
}

void Table::showBoard(bool reset)
{
    dismissPreview();
    screens->setCurrentIndex(0);
    const auto& player=game->activePlayer();
    const bool picking=game->phase()==Phase::Draw;
    const auto stage=game->stage()==RoundStage::Regular?"":game->stage()==RoundStage::Final?" · 最后一轮":" · 本轮收尾";
    const bool longName=playerName(player.name).size()>8;
    status->setStyleSheet(longName?"font-size:14px;":"");
    status->setText(QString(longName?"第 %1 轮%2  ·  %4 分  /  门槛 %5\n%3":"第 %1 轮%2    /    %3    ·    %4 分    /    门槛 %5")
        .arg(game->round()).arg(stage).arg(playerName(player.name)).arg(player.immediate)
        .arg(game->rules().scoreTarget(game->rival().has_value())));
    QStringList scores;
    for(const auto& s:game->scores()) scores<<playerName(s.name)+"  "+QString::number(s.immediate);
    status->setToolTip(scores.join("\n"));
    rest->setVisible(!picking && game->canRest());
    marketLabels[0]->setText(game->rules().base?"资源牌":"野外牌");
    marketLabels[1]->setText(game->rules().base?"黄金牌":"调查牌");
    marketTitle->setText(picking?"补一张 · 选框内明牌或暗抽":"公共牌区");
    for(int i=0;i<6;++i) {
        auto* b=market[i];
        auto src=drawSources.at(i);
        bool valid=game->market().canDraw(src);
        b->setChecked(picking && valid);
        b->setEnabled(true);
        b->setCursor(picking && valid?Qt::PointingHandCursor:Qt::ArrowCursor);
        if(i%3==2) {
            const auto kind=i<3?Kind::Field:Kind::Survey;
            auto label=QString("暗抽  ·  %1").arg(game->market().deckSize(kind));
            if(game->rules().base)
                if(auto k=game->market().topKingdom(game->catalog(),kind)) label=art::name(*k,true)+"  "+label;
            b->setText(label);
            b->setEnabled(valid && picking);
        } else if(auto id=game->market().visible(src)) {
            thumbnail(b,game->catalog().at(*id),Side::Front);
        } else {
            b->setIcon({}); b->setText("空位"); b->setToolTip({}); b->setEnabled(false);
        }
    }
    showGoals();
    view->load(*game,game->actor(),reset);
    choose(-1,Side::Front);
    view->setFocus();
}

void Table::choose(int index,Side face)
{
    const auto& player=game->activePlayer();
    selected=index; side=face;
    for(int i=0;i<3;++i) {
        auto* b=hand[i];
        const bool present=i<int(player.hand.size());
        b->setVisible(present);
        b->setChecked(i==index);
        b->setEnabled(game->phase()==Phase::Place);
        if(present) thumbnail(b,game->catalog().at(player.hand[i]),i==index?side:Side::Front);
    }
    flip->setEnabled(index>=0);
    if(index<0) view->select(nullptr,face,{});
    else {
        const auto id=player.hand.at(index);
        view->select(&game->catalog().at(id),face,player.board.previews(game->catalog(),id,face));
        if(!view->options().empty()) {
            bool visible=false;
            for(const auto& m:view->options())
                visible |= view->viewport()->rect().contains(view->mapFromScene(BoardView::center(m.first)));
            if(!visible || (view->scene()->items().size()==1 && view->transform().m11()<=1.08)) view->fit();
        }
    }
    info(nullptr);
}

void Table::info(const Placement* preview)
{
    const auto& player=game->activePlayer();
    const auto current=player.board.visible(game->catalog());
    QStringList counts,delta;
    for(int i=0;i<7;++i) {
        const auto symbol=art::name(Symbol(i),game->rules().base);
        counts<<symbol+QString::number(current[i]);
        const int diff=preview?preview->after[i]-current[i]:0;
        if(diff) delta<<symbol+(diff>0?"+":"")+QString::number(diff);
    }
    resources->setText(counts.mid(0,4).join("   ")+"\n"+counts.mid(4).join("   "));
    if(preview) {
        hint->setText(QString("预计 +%1 分   ·   覆盖 %2 角   ·   %3\n点击落点确认，右键取消")
            .arg(preview->points).arg(preview->covered.size()).arg(delta.empty()?"资源不变":delta.join("  ")));
    } else if(game->phase()==Phase::Draw) {
        hint->setText(feedback+"    ·    请在右侧补牌（I 只看牌）");
    } else if(selected>=0) {
        const auto& card=game->catalog().at(player.hand.at(selected));
        const auto& f=card.face(side);
        QString guide="悬停预览，点击虚线框内的 ＋ 放置";
        if(view->options().empty()) {
            QStringList lacking;
            auto need=[&](Symbol symbol,int required){
                int n=required-count(current,symbol);
                if(n>0) lacking<<art::name(symbol,f.base)+" × "+QString::number(n);
            };
            for(int i=0;i<4;++i) need(Symbol(i),f.cost[i]);
            need(card.habitat,f.nativeNeeded);
            need(nextHabitat(card.habitat),f.nextNeeded);
            guide=(lacking.isEmpty()?QString("没有合法落点"):("资源不足，还缺"+lacking.join("、")))+"，请翻面或换牌";
        }
        hint->setText(art::reward(f)+"  ·  "+art::needs(card,f)+"\n"+guide);
    } else if(rest->isVisible()) hint->setText("所有牌面均无合法落点，请休整");
    else hint->setText((feedback.isEmpty()?QString():feedback+"  ·  ")+"请选择手牌\n悬停放大  /  I 看牌  /  拖动平移  /  滚轮缩放  /  空格适应");
}

void Table::place(Coord where)
{
    if(screens->currentIndex()!=0 || selected<0 || game->phase()!=Phase::Place) return;
    const auto id=game->activePlayer().hand.at(selected);
    auto result=game->place(game->actor(),id,side,where);
    if(!result) {hint->setText(QString::fromStdString(result.error));return;}
    feedback=QString("放置成功  +%1 分").arg(result.points);
    advance();
}

void Table::draw(int slot)
{
    market.at(slot)->setChecked(false);
    if(game->phase()!=Phase::Draw || screens->currentIndex()!=0) return;
    if(game->draw(game->actor(),drawSources.at(slot))) advance();
}

void Table::advance()
{
    view->select(nullptr,Side::Front,{});
    selected=-1;
    if(game->phase()==Phase::Draw) {showBoard(false);return;}
    if(game->phase()==Phase::Rival) {
        const auto result=game->playRival();
        feedback+=QString("  ·  %1 +%2 分（共 %3）").arg(game->isTybor()?"Tybor":"Ranger")
                     .arg(result.points).arg(game->rival()->points);
    }
    if(game->phase()==Phase::Finished) {
        finish();
    } else if(!game->rival()) {
        feedback.clear();
        pause("请交给  "+QString::number(game->actor()+1)+" 号  "+playerName(game->activePlayer().name)+"\n确认后查看自己的手牌");
    } else showBoard(false);
}

bool Table::check(const QString& dir)
{
    auto snap=[&](QString name) {
        QApplication::processEvents();
        return dir.isEmpty() || window()->grab()
            .save(QDir(dir).filePath(name+".png"));
    };
    auto mouse=[&](QEvent::Type type,QPoint pos,Qt::MouseButton key,Qt::MouseButtons down) {
        QMouseEvent e(type,QPointF(pos),QPointF(view->viewport()->mapToGlobal(pos)),key,down,Qt::NoModifier);
        QApplication::sendEvent(view->viewport(),&e);
    };
    if(!game || game->phase()!=Phase::Place || !hand[0]->isVisible()) return false;
    for(int mode=0;mode<5;++mode) {
        std::vector<std::string> names{"林溪"};
        if(mode==2) names={"青松森林生态调查队记录员甲","白露森林生态调查队记录员乙","林溪森林生态调查队记录员丙","云杉森林生态调查队记录员丁"};
        if(mode>=3) names={"青松","白露"};
        auto rules=mode==1?RuleConfig::tybor(Opponent::Standard):mode==3?RuleConfig::classic():RuleConfig::quick();
        rules.atlas=mode==1 || mode==3;
        if(mode==4) rules=RuleConfig::foundation();
        start(std::make_unique<Game>(names,42,rules),false,42);
        window()->resize(860,600);
        for(std::size_t i=0;i<names.size();++i) {
            if(mode>=2) {
                if(opening->isVisible() || !resume->isVisible()) return false;
                resume->click();
            }
            if(!opening->isVisible() || game->actor()!=i || confirm->isEnabled()) return false;
            camps[i%2]->click();
            if(mode==4) {
                if(initial[0]->isVisible() || offers[0]->isVisible() || !confirm->isEnabled()) return false;
                if(!i && !snap("base-start")) return false;
                confirm->click();
                if(camps[0]->isEnabled() || !offers[0]->isVisible()) return false;
                if(!i && !snap("base-goal")) return false;
            }
            if(confirm->isEnabled()) return false;
            offers[1-i%2]->click();
            if(!confirm->isEnabled()) return false;
            escape();
            if(opening->isVisible()) return false;
            resume->click();
            if(!confirm->isEnabled() || !offers[1-i%2]->isChecked() || !camps[i%2]->isChecked()) return false;
            if(mode==2 && !i && !snap("opening-long")) return false;
            if(!mode && !snap("opening")) return false;
            confirm->click();
            const auto& player=game->playerAt(i);
            if(player.privateGoal!=player.offeredGoals[1-i%2] ||
               player.board.tiles().at({0,0}).side!=(i%2?Side::Back:Side::Front)) return false;
        }
        int turn=0;
        while(game->phase()!=Phase::Finished && turn<(mode==4?90:65)) {
            if(mode>=2) {
                if(hand[0]->isVisible() || !resume->isVisible()) return false;
                resume->click();
            }
            if(game->phase()!=Phase::Place || !hand[0]->isVisible()) return false;
            if(mode==4 && !turn && !snap("base-board")) return false;
            if(mode==2 && !turn && !snap("long-board")) return false;
            if(!mode && !turn) {
                window()->resize(860,600);
                if(!snap("compact") || hand[0]->height()<98 || window()->size()!=QSize(860,600)) return false;
                window()->resize(1120,720);
                QApplication::processEvents();
                hand[0]->click();
                mouse(QEvent::MouseButtonPress,{20,20},Qt::RightButton,Qt::RightButton);
                if(selected!=-1) return false;
                escape();
                if(hand[0]->isVisible()) return false;
                resume->click();
            }
            if(game->canRest()) {rest->click();++turn;continue;}
            hand[0]->click();
            if(turn%2==0 || view->options().empty()) flip->click();
            if(view->options().empty() || (turn%2==0 && side!=Side::Back)) return false;
            if(mode<3 && turn==(mode==2?16:3)) {
                auto count=game->events().size();
                auto actor=game->actor();
                standings->click();
                if(!overview->isVisible() || hand[0]->isVisible() || targets->isVisible()) return false;
                if(!snap(mode==2?"ranking":"bot")) return false;
                const auto scores=game->scores();
                for(std::size_t j=0;j<scores.size();++j) {
                    ranks[j]->click();
                    if(j && scores[seats[j-1]].immediate<scores[seats[j]].immediate) return false;
                    if(mode<2 && seats[j]==1) {
                        if(!botStats->isVisible()) return false;
                    } else if(!observer->isVisible() || !observer->options().empty() ||
                        std::size_t(observer->scene()->items().size())!=game->playerAt(seats[j]).board.tiles().size()) return false;
                }
                escape();
                progress->click();
                const auto& p=game->activePlayer();
                int points=0;
                for(auto id:{game->publicGoals()[0],game->publicGoals()[1],p.privateGoal.value()})
                    points+=scoreGoal(game->catalog(),p.board,game->objectivesTable().at(id)).points;
                if(!goalTotal->text().endsWith(QString("预计 %1 分").arg(points+p.immediate))) return false;
                if(!goalsPage->isVisible() || !snap(mode==2?"goals-small":"goals")) return false;
                escape();
                if(actor!=game->actor() || game->events().size()!=count || selected!=0) return false;
            }
            fitButton->click();
            const auto moves=view->options();
            auto m=*std::min_element(moves.begin(),moves.end(),[](const auto& a,const auto& b){
                return BoardView::center(a.first).manhattanLength()<BoardView::center(b.first).manhattanLength();
            });
            const auto center=BoardView::center(m.first);
            const auto pos=view->mapFromScene(center);
            if(!turn) {
                view->zoom(1.2,pos);
                if((view->mapFromScene(center)-pos).manhattanLength()>3) return false;
                mouse(QEvent::MouseButtonPress,pos,Qt::LeftButton,Qt::LeftButton);
                auto dest=pos+QPoint(34,0);
                mouse(QEvent::MouseMove,dest,Qt::NoButton,Qt::LeftButton);
                mouse(QEvent::MouseButtonRelease,dest,Qt::LeftButton,Qt::NoButton);
                if((view->mapFromScene(center)-dest).manhattanLength()>3 || game->phase()!=Phase::Place) return false;
                fitButton->click();
            }
            mouse(QEvent::MouseMove,pos,Qt::NoButton,Qt::NoButton);
            if(!hint->text().contains(QString("预计 +%1 分").arg(m.second.points))) return false;
            if(!mode && turn==3 && !snap("board")) return false;
            const int before=game->activePlayer().immediate;
            const int cards=view->scene()->items().size();
            mouse(QEvent::MouseButtonPress,pos,Qt::LeftButton,Qt::LeftButton);
            mouse(QEvent::MouseButtonRelease,pos,Qt::LeftButton,Qt::NoButton);
            if(game->phase()==Phase::Draw) {
                const auto& player=game->activePlayer();
                if(player.immediate!=before+m.second.points || player.board.visible(game->catalog())!=m.second.after ||
                   view->scene()->items().size()!=cards+1 || hand[0]->isEnabled()) return false;
                if(!mode && turn==3 && !snap("draw")) return false;
                for(int j=0;j<6;++j) {
                    int slot=(turn+j)%6;
                    if(game->market().canDraw(drawSources[slot])) {market[slot]->click();break;}
                }
                if(game->phase()==Phase::Draw) return false;
            } else if(game->phase()!=Phase::Finished && selected>=0) return false;
            ++turn;
        }
        if(!game->result() || !finishPage->isVisible()) return false;
        for(auto i:game->result()->winners)
            if(!victory->text().contains(QString::fromStdString(game->result()->rows[i].name))) return false;
        for(const auto& row:game->result()->rows)
            if(!details->text().contains(QString("=    %1 分").arg(row.total()))) return false;
        if(mode==1 && !snap("tybor-result")) return false;
        if(mode==2 && !snap("result")) return false;
        if(mode==4) {
            returnHome->click();
            if(game || isVisible()) return false;
            break;
        }
        again->click();
        if(currentSeed==42 || game->phase()!=Phase::Setup || game->result() || selected!=-1 ||
           game->rules().opponent!=rules.opponent || game->rules().atlas!=rules.atlas ||
           game->rules().regularRounds!=rules.regularRounds || game->round()!=1) return false;
        for(std::size_t i=0;i<names.size();++i)
            if(game->playerAt(i).name!=names[i] || game->playerAt(i).privateGoal) return false;
    }
    return true;
}

bool Table::checkSafety(const QString& dir)
{
    auto snap=[&](QString name) {
        QApplication::processEvents();
        return dir.isEmpty() || window()->grab().save(QDir(dir).filePath(name+".png"));
    };
    auto cancel=[]{
        QTimer::singleShot(0,[]{
            if(auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->reject();
        });
    };
    if(!quickStart || game->phase()!=Phase::Place) return false;
    window()->resize(860,600);
    QApplication::processEvents();
    if(!snap("first-hand")) return false;
    hand[0]->click();
    flip->click();
    if(!snap("first-place")) return false;
    view->zoom(1.25,{100,120});
    auto center=view->mapToScene(QPoint(100,120));
    auto transform=view->transform();
    auto count=game->events().size();
    for(auto* b:{inspectButton,helpButton,standings,progress}) {
        b->click();
        if(b==inspectButton) {
            for(auto* source:sources) {
                source->click();
                if(!viewer->isVisible() || legend->text().isEmpty()) return false;
            }
            if(!snap("inspect")) return false;
        }
        if(b==helpButton && !snap("manual")) return false;
        escape();
        if(game->events().size()!=count || game->phase()!=Phase::Place || selected!=0 ||
           side!=Side::Back || view->transform()!=transform || view->mapToScene(QPoint(100,120))!=center) return false;
    }
    cancel();
    if(window()->close() || !isVisible() || !game || selected!=0) return false;
    window()->resize(1920,1080);
    if(!snap("wide") || window()->size()!=QSize(1920,1080)) return false;
    window()->resize(860,600);
    if(view->options().empty()) return false;
    place(view->options().front().first);
    if(game->phase()!=Phase::Draw) return false;
    if(!snap("first-draw")) return false;
    count=game->events().size();
    inspectButton->click();
    sources[3]->click();
    escape();
    if(game->phase()!=Phase::Draw || game->events().size()!=count) return false;
    auto sendMouse=[&](QEvent::Type type,QPoint pos) {
        QMouseEvent e(type,QPointF(pos),QPointF(market[0]->mapToGlobal(pos)),Qt::LeftButton,
                      type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(market[0],&e);
    };
    QKeyEvent repeat(QEvent::KeyPress,Qt::Key_Space,Qt::NoModifier," ",true);
    QApplication::sendEvent(market[0],&repeat);
    if(market[0]->isDown()) return false;
    auto pt=market[0]->rect().center();
    sendMouse(QEvent::MouseButtonPress,pt);
    sendMouse(QEvent::MouseMove,pt+QPoint(32,0));
    sendMouse(QEvent::MouseButtonRelease,pt);
    sendMouse(QEvent::MouseButtonDblClick,pt);
    sendMouse(QEvent::MouseButtonRelease,pt);
    if(game->events().size()!=count || game->phase()!=Phase::Draw) return false;
    market[0]->click();
    count=game->events().size();
    market[0]->click();
    if(game->events().size()!=count || game->phase()!=Phase::Place) return false;
    pause("对局暂停");
    cancel();
    exitGame->click();
    if(!game || !resume->isVisible() || game->events().size()!=count) return false;
    resume->click();
    // Complete two consecutive practice games using the same controls.
    for(int match=0;match<2;++match) {
        for(int t=0;t<100 && !game->result();++t) {
            if(game->canRest()) rest->click();
            else {
                hand[0]->click();
                flip->click();
                if(view->options().empty()) return false;
                place(view->options().front().first);
            }
            if(game->phase()==Phase::Draw) for(int i=0;i<6;++i)
                if(game->market().canDraw(drawSources[i])) {market[i]->click();break;}
        }
        if(!game->result()) return false;
        auto old=currentSeed;
        again->click();
        const auto& p=game->activePlayer();
        if(old==currentSeed || game->result() || game->round()!=1 || game->phase()!=Phase::Place ||
           p.privateGoal!=p.offeredGoals[0] || p.board.tiles().size()!=1 ||
           p.board.tiles().at({0,0}).side!=Side::Back || p.immediate || selected!=-1) return false;
    }
    start(std::make_unique<Game>(std::vector<std::string>{"松","云","风"},17));
    for(int i=0;i<3;++i) {
        resume->click();
        if(!opening->isVisible() || confirm->isEnabled()) return false;
        camps[1]->click(); offers[0]->click();
        inspect(2);
        if(!viewer->isVisible()) return false;
        escape();
        if(!opening->isVisible() || !confirm->isEnabled()) return false;
        confirm->click();
        if(!resume->isVisible() || opening->isVisible() || hand[0]->isVisible()) return false;
    }
    resume->click();
    auto actor=game->actor();
    hand[0]->click(); flip->click();
    if(view->options().empty()) return false;
    place(view->options().front().first);
    QEnterEvent enter(QPointF(),QPointF(),QPointF(1,1));
    QApplication::sendEvent(market[0],&enter);
    if(!hoverCard->isVisible() || !snap("hover")) return false;
    market[0]->click();
    if(game->actor()==actor || hoverCard->isVisible() || targets->isVisible() || hand[0]->isVisible() ||
       viewer->isVisible() || !resume->isVisible() || !snap("handoff")) return false;
    resume->click();
    const auto& next=game->activePlayer();
    if(hand[0]->accessibleName()!=QString::fromStdString(game->catalog().at(next.hand[0]).name) ||
       !targets->text().contains(QString::fromStdString(game->objectivesTable().at(*next.privateGoal).name))) return false;

    // A sealed camp fixture isolates the geometry failure from the resource check.
    const auto original=makeCatalog();
    std::vector<Card> cards;
    for(auto kind:{Kind::Base,Kind::Field,Kind::Survey}) {
        for(auto id:original.ids(kind)) {
            auto card=original.at(id);
            if(kind==Kind::Base) for(auto& face:card.faces) face.ports.fill(Symbol::Closed);
            if(kind==Kind::Survey) card.faces[0].nativeNeeded=5;
            cards.push_back(card);
        }
    }
    start(std::make_unique<Game>(Catalog(std::move(cards)),std::vector<std::string>{"松","云"},std::nullopt,42),true,42);
    resume->click();
    hand[0]->click();
    if(!rest->isVisible() || !hint->text().contains("没有合法落点")) return false;
    hand[2]->click();
    if(!hint->text().contains("资源不足")) return false;
    rest->click();
    resume->click();
    rest->click();
    return game->endReason()==EndReason::Stalemate && finishPage->isVisible();
}
