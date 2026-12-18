#include "table.hpp"
#include "assets.hpp"
#include "cardart.hpp"
#include "effects.hpp"
#include "fulltable.hpp"
#include "scoreboard.hpp"
#include <QBoxLayout>
#include <QButtonGroup>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QToolTip>
#include <algorithm>
#include <numeric>

using namespace canopy;
namespace {
QString str(const std::string& s) {return QString::fromStdString(s);}
QString seatName(std::size_t seat,const std::string& name)
{
    return QString("%1 号  ").arg(seat+1)+str(name);
}
QPixmap goalImage(const Goal& g)
{
    QPixmap pix(600,380);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    art::drawGoal(p,pix.rect(),g);
    return pix;
}
QLabel* line(QBoxLayout* box,QString text={},int size=16)
{
    auto* l=new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setAlignment(Qt::AlignCenter);
    l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    l->setStyleSheet(QString("font-size:%1px;%2").arg(size).arg(size>=18?"font-weight:bold;color:#165346;":""));
    box->addWidget(l);
    return l;
}
QPushButton* action(QBoxLayout* box,QString text)
{
    auto* b=new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    box->addWidget(b);
    return b;
}
QString requirement(const Goal& g)
{
    if(!g.patterns.empty()) return QString("按图示方向排列三张王国牌，不可镜像");
    QStringList parts;
    for(int i=0;i<7;++i) if(g.required[i]) parts<<art::name(Symbol(i))+" × "+QString::number(g.required[i]);
    return parts.join("   ");
}
}

void Table::buildPages()
{
    auto page=[&](QWidget*& widget){
        widget=new QWidget;
        screens->addWidget(widget);
        auto* box=new QVBoxLayout(widget);
        box->setContentsMargins(24,16,24,16);
        box->setSpacing(8);
        return box;
    };
    auto backButton=[&](QBoxLayout* box){
        connect(action(box,"返回我的棋盘   Esc"),&QPushButton::clicked,this,&Table::escape);
    };
    auto* setup=page(opening);
    auto* bar=new QHBoxLayout;
    setup->addLayout(bar);
    openingTitle=line(bar,{},18);
    bar->setStretch(0,1);
    connect(action(bar,"暂停"),&QPushButton::clicked,this,&Table::escape);
    openingInspect=action(bar,"看牌");
    connect(openingInspect,&QPushButton::clicked,this,[this]{inspect(0);});
    connect(action(bar,"玩法指南"),&QPushButton::clicked,this,&Table::guide);
    publicNames=line(setup);
    auto* colorRow=new QHBoxLayout;
    colorRow->addStretch();
    auto* colorLbl=new QLabel("棋子颜色：");
    colorLbl->setStyleSheet("font-size:14px;font-weight:bold;color:#785129;");
    colorRow->addWidget(colorLbl);
    auto* colorGroup=new QButtonGroup(opening);
    const char* colorNames[]{"红","蓝","绿","黄"};
    for(int i=0;i<4;++i) {
        auto* cb=colorButtons[i]=new QPushButton(colorNames[i]);
        cb->setCheckable(true);
        cb->setCursor(Qt::PointingHandCursor);
        cb->setStyleSheet("QPushButton {min-height:28px;padding:2px 10px;border:2px solid #cbbd99;border-radius:14px;background:#fffaf0;}"
                          "QPushButton:checked {border-color:#b47822;background:#ffdc86;font-weight:bold;}"
                          "QPushButton:disabled {opacity:0.4;color:#999;}");
        if(auto tok=art::tokenPixmap(i); !tok.isNull()) {
            cb->setIcon(QIcon(tok)); cb->setIconSize({20,20});
        }
        colorGroup->addButton(cb,i);
        colorRow->addWidget(cb);
    }
    connect(colorGroup,&QButtonGroup::idClicked,this,[this](int id){
        if(game) playerColors[game->actor()%4]=id;
    });
    colorRow->addStretch();
    setup->addLayout(colorRow);
    auto* body=new QHBoxLayout;
    setup->addLayout(body,1);
    auto* choices=new QVBoxLayout;
    body->addLayout(choices,3);
    for(int row=0;row<2;++row) {
        choices->addStretch();
        auto* heading=line(choices,row?"02    保留一张秘密目标":"01    选择营地面    /    左正面  ·  右背面",18);
        if(row) goalHeading=heading;
        auto* pair=new QHBoxLayout;
        choices->addLayout(pair);
        auto* group=new QButtonGroup(opening);
        for(int i=0;i<2;++i) {
            auto* b=(row?offers:camps)[i]=action(pair,"");
            b->setCheckable(true);
            b->setIconSize({252,160});
            b->setStyleSheet("QPushButton {min-height:164px;padding:2px;border:3px solid #e3d8bc;}"
                             "QPushButton:hover {border-color:#547e6b;}"
                             "QPushButton:checked {background:#ffdc86;border-color:#b47822;}");
            group->addButton(b,i);
        }
        connect(group,&QButtonGroup::idClicked,this,[this,row](int i){
            (row?goalChoice:campChoice)=i;
            confirm->setEnabled(campChoice>=0 && (goalChoice>=0 || camps[0]->isEnabled()));
        });
    }
    starterHint=line(choices);
    starterHint->setWordWrap(true);
    choices->addStretch();
    auto* cards=new QVBoxLayout;
    body->addLayout(cards,1);
    cards->addStretch();
    handHeading=line(cards,"起始手牌",18);
    for(auto& l:initial) l=line(cards);
    cards->addStretch();
    confirm=action(setup,"确认营地与秘密目标");
    confirm->setObjectName("bright");
    connect(confirm,&QPushButton::clicked,this,&Table::confirmOpening);

    auto* board=page(overview);
    line(board,"实时排行   /   公开信息",23);
    line(board,"按当前分数排序，玩家目标分在终局结算。点击名字查看公开棋盘或对手统计。",14);
    auto* columns=new QHBoxLayout;
    board->addLayout(columns,1);
    auto* list=new QVBoxLayout;
    columns->addLayout(list);
    for(int i=0;i<4;++i) {
        auto* b=ranks[i]=action(list,"");
        b->setFixedWidth(256);
        b->setIconSize({26,26});
        b->setStyleSheet("QPushButton {min-height:60px;font-size:13px;text-align:left;padding-left:10px;} QPushButton:checked {background:#175445;color:#fff6de;}");
        b->setCheckable(true);
        connect(b,&QPushButton::clicked,this,[this,i]{observe(seats[i]);});
    }
    list->addStretch();
    overviewScoreBoard=new ScoreBoardWidget;
    overviewScoreBoard->setMinimumWidth(145);
    overviewScoreBoard->setMaximumWidth(195);
    columns->addWidget(overviewScoreBoard);
    auto* right=new QVBoxLayout;
    columns->addLayout(right,1);
    observed=line(right,{},16);
    observed->setWordWrap(true);
    opponentBoard=new BoardView;
    right->addWidget(opponentBoard,1);
    botStats=line(right,{},20);
    botStats->setStyleSheet("background:#103e37;color:#fff1c5;font-size:18px;border-radius:8px;");
    right->setStretchFactor(botStats,1);
    observeFit=action(list,"适应全局");
    connect(observeFit,&QPushButton::clicked,opponentBoard,&BoardView::fit);
    backButton(board);

    fullTablePage=new FullTableView;
    screens->addWidget(fullTablePage);
    fullTablePage->inspectSeat=[this](std::size_t seat){ showStandings(); observe(seat); };
    fullTablePage->closeView=[this]{ screens->setCurrentIndex(0); };
    auto* ftKey=new QShortcut(QKeySequence(Qt::Key_M),fullTablePage);
    ftKey->setAutoRepeat(false);
    connect(ftKey,&QShortcut::activated,this,[this]{ screens->setCurrentIndex(0); });

    auto* objectives=page(goalsPage);
    line(objectives,"目标进度",24);
    goalTotal=line(objectives);
    auto* row=new QHBoxLayout;
    objectives->addLayout(row,1);
    for(int i=0;i<3;++i) {
        auto* col=new QVBoxLayout;
        row->addLayout(col,1);
        col->addStretch();
        line(col,i==2?"秘密目标":QString("公共目标  %1").arg(i+1),18);
        goalImages[i]=line(col);
        goalNotes[i]=line(col,{},15);
        goalNotes[i]->setWordWrap(true);
        col->addStretch();
    }
    line(objectives,"同一位置目标内，每张牌只能使用一次。覆盖角会改变可见资源，目标分随棋盘变化。",14);
    backButton(objectives);

    auto* end=page(finishPage);
    end->addStretch();
    victory=line(end,{},25);
    victory->setWordWrap(true);
    victory->setStyleSheet("background:#164d40;color:#ffdda0;font-size:23px;font-weight:bold;padding:16px;border-radius:9px;");
    summaryLine=line(end);
    details=line(end,{},15);
    details->setWordWrap(true);
    details->setStyleSheet("background:#fffaf0;border:1px solid #d6c49e;border-radius:8px;padding:12px;font-size:15px;");
    end->addStretch();
    again=action(end,"再来一局    ·    保留设置");
    connect(again,&QPushButton::clicked,this,&Table::replay);
    returnHome=action(end,"返回主菜单");
    returnHome->setObjectName("bright");
    connect(returnHome,&QPushButton::clicked,exitGame,&QPushButton::click);
    confetti=new ui::ConfettiOverlay(finishPage);
}

void Table::showOpening()
{
    const auto& p=game->activePlayer();
    openingTitle->setText("开局准备    /    "+seatName(game->actor(),p.name));
    QStringList goals,conditions;
    for(auto id:game->publicGoals()) {
        const auto& g=game->objectivesTable().at(id);
        conditions<<str(g.name)+"   "+requirement(g);
        goals<<str(g.name)+QString("  %1 分 / 组").arg(g.points);
    }
    publicNames->setToolTip(conditions.join("\n"));
    publicNames->setText("公共目标     "+goals.join("     ·     "));
    for(int i=0;i<2;++i) {
        const auto& g=game->objectivesTable().at(p.offeredGoals[i]);
        offers[i]->setIcon(QIcon(goalImage(g)));
        offers[i]->setAccessibleDescription(requirement(g));
        offers[i]->setAccessibleName(str(g.name));
        camps[i]->setIcon(QIcon(cardImage(game->catalog().at(p.camp),i?Side::Back:Side::Front)));
        camps[i]->setAccessibleName(i?"营地背面":"营地正面");
        for(auto* b:{camps[i],offers[i]}) {
            b->group()->setExclusive(false);
            b->setChecked(false);
            b->group()->setExclusive(true);
        }
    }
    for(int i=0;i<3;++i) {
        const auto& card=game->catalog().at(p.hand.at(i));
        initial[i]->setPixmap(cardImage(card,Side::Front).scaledToWidth(182,Qt::SmoothTransformation));
        initial[i]->setAccessibleDescription(art::reward(card.face(Side::Front))+"  ·  "+art::needs(card,card.face(Side::Front)));
    }
    campChoice=goalChoice=-1;
    confirm->setEnabled(false);
    const std::size_t actor=game->actor();
    std::array<bool,4> taken{};
    for(std::size_t s=0;s<actor;++s) taken[playerColors[s]%4]=true;
    if(taken[playerColors[actor]%4]) {
        for(int c=0;c<4;++c) if(!taken[c]) { playerColors[actor]=c; break; }
    }
    for(int c=0;c<4;++c) {
        colorButtons[c]->setEnabled(!taken[c]);
        colorButtons[c]->setChecked(playerColors[actor]==c);
    }
    revealOpening(false);
    screens->setCurrentWidget(opening);
}

void Table::revealOpening(bool reveal)
{
    starterHint->setVisible(!reveal);
    if(!reveal) {
        const auto& camp=game->catalog().at(game->activePlayer().camp);
        QStringList lines;
        for(auto side:{Side::Front,Side::Back}) {
            const auto& f=camp.face(side);
            QStringList corners;
            for(auto s:f.ports) corners<<art::name(s);
            lines<<(side==Side::Front?"正面":"背面")+QString("  ·  中心  ")+art::centers(f)
                +"\n左上起顺时针    "+corners.join(" / ");
        }
        starterHint->setText(lines.join("\n\n")+"\n\n中心资源一直保留。角被盖住后，上面的资源就不算了。");
    }
    goalHeading->setVisible(reveal);
    handHeading->setVisible(reveal);
    publicNames->setVisible(reveal);
    for(auto* l:initial) l->setVisible(reveal);
    for(auto* b:offers) b->setVisible(reveal);
    for(auto* b:camps) b->setEnabled(!reveal);
    openingInspect->setEnabled(reveal);
    confirm->setText(reveal?"确认营地与秘密目标":"锁定起始牌，再看手牌和目标");
}

void Table::confirmOpening()
{
    if(campChoice>=0 && camps[0]->isEnabled()) {
        revealOpening(true);
        confirm->setEnabled(false);
        return;
    }
    if(campChoice<0 || goalChoice<0 || game->phase()!=Phase::Setup) return;
    if(!game->setup(game->actor(),campChoice?Side::Back:Side::Front,goalChoice)) return;
    if(game->rival()) showBoard(true);
    else pause(QString(game->phase()==Phase::Setup?"开局准备":"先手行动")+"   /   请交给  "+
               seatName(game->actor(),game->activePlayer().name)+"\n请其他玩家移开视线");
}

void Table::showStandings()
{
    dismissPreview();
    const auto scores=game->scores();
    std::iota(seats.begin(),seats.end(),0);
    std::stable_sort(seats.begin(),seats.begin()+scores.size(),[&](auto a,auto b){
        return scores[a].immediate>scores[b].immediate;
    });
    int rank=1;
    for(std::size_t i=0;i<ranks.size();++i) {
        ranks[i]->setVisible(i<scores.size());
        if(i>=scores.size()) continue;
        const auto& s=scores[seats[i]];
        if(i && s.immediate!=scores[seats[i-1]].immediate) rank=int(i)+1;
        auto title=seatName(seats[i],s.name);
        const bool isBot=game->rival() && seats[i]==1;
        if(!isBot && seats[i]==game->firstPlayer()) title="★ "+title;
        if(ranks[i]->fontMetrics().horizontalAdvance(title)>200) title.insert(12,"\n");
        ranks[i]->setIcon(QIcon(art::tokenPixmap(playerColors[seats[i]%4])));
        ranks[i]->setText(title.replace("&","&&")+
            QString("\n第 %1 名    ·    %2 分").arg(rank).arg(s.immediate));
    }
    refreshScoreBoards(false);
    screens->setCurrentWidget(overview);
    observe(seats[0]==game->actor()?seats[1]:seats[0]);
}

void Table::observe(std::size_t seat)
{
    for(int i=0;i<4;++i) ranks[i]->setChecked(seats[i]==seat);
    bool bot=game->rival() && seat==1;
    opponentBoard->setVisible(!bot);
    observeFit->setVisible(!bot);
    botStats->setVisible(bot);
    if(bot) {
        const auto& rival=*game->rival();
        observed->setText("自动对手按收集规则行动，没有铺牌棋盘");
        QStringList counts;
        for(int i=0;i<4;++i) counts<<art::name(Symbol(i))+"  "+QString::number(rival.habitatVisits[i]);
        botStats->setText(QString("Tybor    /    %1 分\n\n王国收集\n\n%2\n\n达成条件的黄金牌直接得分")
            .arg(rival.points).arg(counts.join("    ")));
        opponentBoard->scene()->clear();
    } else {
        const auto& p=game->playerAt(seat);
        observed->setText(seatName(seat,p.name)+"    /    公开棋盘    ·    只读");
        overview->layout()->activate();
        opponentBoard->load(*game,seat,true);
    }
}

void Table::showGoals()
{
    const auto& p=game->activePlayer();
    auto counts=p.board.visible(game->catalog());
    QStringList lines;
    int total=0;
    for(auto id:{game->publicGoals()[0],game->publicGoals()[1],p.privateGoal.value()}) {
        int i=lines.size();
        const auto& g=game->objectivesTable().at(id);
        auto score=scoreGoal(game->catalog(),p.board,g);
        total+=score.points;
        QString progressText=QString("%1 组  ·  %2 分").arg(score.groups).arg(score.points);
        lines<<(i==2?"私  ":"公  ")+str(g.name)+"   "+progressText;
        goalImages[i]->setPixmap(goalImage(g).scaledToWidth(252,Qt::SmoothTransformation));
        QStringList missing;
        for(int j=0;j<7;++j) {
            int n=g.required[j]*(score.groups+1)-counts[j];
            if(n>0) missing<<art::name(Symbol(j))+" × "+QString::number(n);
        }
        goalNotes[i]->setText(progressText+"\n\n"+(g.patterns.empty()?"下一组还需\n"+missing.join("   "):requirement(g)));
    }
    targets->setText(lines.join("\n"));
    targets->setToolTip("按当前棋盘估算，点击目标进度查看详情");
    progress->setText(QString("目标进度    ·    预计 %1 分    →").arg(total));
    goalTotal->setText(QString("即时 %1 分    +    目标 %2 分    =    当前预计 %3 分").arg(p.immediate).arg(total).arg(p.immediate+total));
}

void Table::finish()
{
    dismissPreview();
    const auto& result=*game->result();
    QStringList names,rows;
    for(auto i:result.winners) names<<QString("%1 号  ").arg(i+1)+str(result.rows[i].name);
    QString headline=result.winners.size()>1?"并列获胜":game->rival() && result.winners.front()==1?"对手获胜":"获胜";
    victory->setText("★   "+headline+"     "+names.join("   /   "));
    QString reason;
    switch(*game->endReason()) {
        case EndReason::ScoreTarget:reason="达到收尾分数";break;
        case EndReason::EmptyDecks:reason="两个牌堆已空";break;
        case EndReason::Stalemate:reason="全轮无进展";break;
    }
    summaryLine->setText(QString("第 %1 轮    /    %2    ·    ").arg(game->round()).arg(reason)+
        (game->rival()?"平分时 Tybor 获胜":"总分相同先比较目标分，再相同则并列"));
    for(std::size_t i=0;i<result.rows.size();++i) {
        const auto& r=result.rows[i];
        bool bot=game->rival() && i==1;
        QStringList goals;
        for(std::size_t j=0;j<r.goals.size();++j) {
            const auto& g=r.goals[j];
            goals<<QString("%1 %2  ×%3  +%4").arg(j==2?"私":"公").arg(str(g.name)).arg(g.groups).arg(g.points);
        }
        rows<<seatName(i,r.name)+QString("      即时 %1    +    %2 %3    =    %4 分")
            .arg(r.immediate).arg(bot?"奖励":"目标").arg(r.goalPoints()).arg(r.total())+"\n"+
            (bot?"Tybor 仅累计直接得分和起始分":goals.join("      "));
    }
    details->setText(rows.join("\n\n"));
    refreshScoreBoards(true,true);
    screens->setCurrentWidget(finishPage);
    bool humanWon=false;
    for(auto w:result.winners) if(!(game->rival() && w==1)) humanWon=true;
    if(confetti) {
        if(humanWon) confetti->start();
        else confetti->stop();
    }
}

