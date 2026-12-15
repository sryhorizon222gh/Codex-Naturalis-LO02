#include "core/game.hpp"
#include "window.hpp"
#include "gallery.hpp"
#include <QApplication>
#include <QComboBox>
#include <QCloseEvent>
#include <QDir>
#include <QLabel>
#include <QListView>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>

using namespace canopy;
namespace {
QLabel* label(QVBoxLayout* layout, QString text, const char* id="")
{
    auto* l=new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(id);
    l->setWordWrap(true);
    layout->addWidget(l);
    return l;
}

QPushButton* button(QVBoxLayout* layout, QString text, const char* id)
{
    auto* b=new QPushButton(text);
    b->setObjectName(id);
    b->setCursor(Qt::PointingHandCursor);
    layout->addWidget(b);
    return b;
}
}

Window::Window()
{
    setWindowTitle("Codex Naturalis  ·  V1.2-beta.2");
    resize(1120,720);
    setMinimumSize(860,600);
    setStyleSheet(R"(
        QWidget {color:#193f35; font:16px "Microsoft YaHei UI";}
        QStackedWidget {background:#f7f1e0;}
        QLabel#kicker {font:bold 12px Georgia; letter-spacing:2px; color:#865d2b;}
        QLabel#title {font:bold 32px "Microsoft YaHei UI";}
        QLabel#hint {font-size:14px; color:#577064;}
        QLabel#version {font:13px Georgia; color:#765934;}
        QLabel#notice {font-size:14px; color:#92451d;}
        QPushButton,QComboBox,QLineEdit {background:#fffaf0; border:1px solid #cbbd99;
            padding:7px 13px; min-height:22px; border-radius:6px;}
        QPushButton {min-height:31px; text-align:left; padding-left:18px;}
        QPushButton:hover,QPushButton:focus,QLineEdit:focus,QComboBox:focus {background:#f0e4c6; border-color:#89632d;}
        QPushButton#practice,QPushButton#play,QPushButton#generate {background:#174f40;color:#fff5dc;border-color:#174f40;}
        QPushButton#practice:hover,QPushButton#play:hover,QPushButton#generate:hover {background:#286a55;}
        QPushButton#back,QPushButton#exit,QPushButton#home {border:none;background:transparent; min-height:20px; padding:5px; color:#745326;}
        QPushButton#back:hover,QPushButton#exit:hover,QPushButton#home:hover {background:#ebdfc1;}
        QComboBox:disabled {color:#6b766e; background:#eee8d9;}
    )");
    auto* outer=new QVBoxLayout(this);
    outer->setContentsMargins(0,0,0,0);
    root=new QStackedWidget;
    outer->addWidget(root);
    auto* landing=new QWidget;
    root->addWidget(landing);
    gallery=new Gallery;
    root->addWidget(gallery);
    table=new Table;
    root->addWidget(table);
    table->home=[this]{pages->setCurrentIndex(Home);root->setCurrentIndex(0);};
    connect(gallery->back,&QPushButton::clicked,this,&Window::back);
    auto* layout=new QHBoxLayout(landing);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    layout->addWidget(new Cover,55);
    pages=new QStackedWidget;
    pages->setMinimumWidth(410);
    layout->addWidget(pages,45);
    auto page=[&](QString caption) {
        auto* w=new QWidget;
        pages->addWidget(w);
        auto* box=new QVBoxLayout(w);
        box->setContentsMargins(42,22,42,22);
        box->setSpacing(10);
        box->addStretch();
        label(box,caption,"kicker");
        return box;
    };
    auto* menu=page("01    /    FIELD STATION");
    label(menu,"林间调查手册","title");
    label(menu,"选择游戏方式，预览本局的营地与目标。","hint");
    menu->addSpacing(6);
    connect(button(menu,"棋盘练习     →","practice"),&QPushButton::clicked,this,[this]{
        root->setCurrentWidget(table);
        const auto seed=QRandomGenerator::global()->generate();
        table->start(std::make_unique<Game>(std::vector<std::string>{"玩家"},seed,RuleConfig::foundation(Opponent::Standard)),true,seed);
    });
    connect(button(menu,"单人游戏     →","solo"),&QPushButton::clicked,this,[this]{openSetup(true);});
    connect(button(menu,"同机多人     ·     2–4 人","local"),&QPushButton::clicked,this,[this]{openSetup(false);});
    connect(button(menu,"卡牌图鉴     ·     86 / 102","gallery"),&QPushButton::clicked,this,[this]{
        root->setCurrentWidget(gallery);
        gallery->back->setFocus();
    });
    connect(button(menu,"玩法指南","guide"),&QPushButton::clicked,this,[this]{pages->setCurrentIndex(Guide);});
    connect(button(menu,"退出游戏","exit"),&QPushButton::clicked,this,&QWidget::close);
    menu->addSpacing(6);
    label(menu,"V1.2-beta.2     /     F11   Fullscreen","version");
    label(menu,"练习自动开局。正式局默认基础玩法，可选扩展。","hint");
    menu->addStretch();

    auto* setup=page("02    /    SETUP");
    heading=label(setup,"","title");
    for (int i=0;i<4;++i) {
        names[i]=new QLineEdit;
        names[i]->setPlaceholderText(QString("玩家 %1 的姓名").arg(i+1));
        names[i]->setMaxLength(20);
        setup->addWidget(names[i]);
    }
    auto combo=[&](QStringList options, QString title) {
        auto* c=new QComboBox;
        c->setAccessibleName(title);
        c->addItems(options);
        setup->addWidget(c);
        return c;
    };
    count=combo({"人数    ·    2 人","人数    ·    3 人","人数    ·    4 人"},"人数");
    opponent=combo({"扩展    ·    Ranger","Atlas Tybor    ·    简单","Atlas Tybor    ·    标准","Atlas Tybor    ·    困难","基础 Tybor    ·    简单","基础 Tybor    ·    标准","基础 Tybor    ·    困难"},"对手");
    deck=combo({"扩展    ·    Original 86","扩展    ·    Atlas 102","基础玩法    ·    102 张"},"牌组");
    pace=combo({"模式    ·    经典","模式    ·    快速"},"模式");
    opponent->setCurrentIndex(5);
    deck->setCurrentIndex(2);
    for(auto* c : {count,opponent,deck,pace})
        connect(c,&QComboBox::currentIndexChanged,this,&Window::refresh);
    notice=label(setup,"","notice");
    connect(button(setup,"生成开局预览     →","generate"),&QPushButton::clicked,this,&Window::preview);
    auto addBack=[&](QVBoxLayout* l) {
        connect(button(l,"←   返回","back"),&QPushButton::clicked,this,&Window::back);
        l->addStretch();
    };
    addBack(setup);

    auto* result=page("03    /    EXPEDITION");
    label(result,"开局预览","title");
    summary=label(result,"","summary");
    result->setSpacing(5);
    label(result,"下一步由每位玩家分别选择营地与秘密目标。","hint");
    connect(button(result,"开始对局     →","play"),&QPushButton::clicked,this,[this]{
        if(!pending) return;
        root->setCurrentWidget(table);
        table->start(std::move(pending),false,pendingSeed);
    });
    connect(button(result,"重新发牌","deal"),&QPushButton::clicked,this,&Window::preview);
    connect(button(result,"返回主菜单","home"),&QPushButton::clicked,this,[this]{pages->setCurrentIndex(Home);});
    addBack(result);

    auto* help=page("04    /    FIELD GUIDE");
    label(help,"玩法指南","title");
    label(help,Table::instructions(),"hint");
    label(help,"F11 全屏    /    Esc 返回","notice");
    addBack(help);
    auto* esc=new QShortcut(QKeySequence(Qt::Key_Escape),this);
    esc->setAutoRepeat(false);
    connect(esc,&QShortcut::activated,this,&Window::back);
    auto* full=new QShortcut(QKeySequence(Qt::Key_F11),this);
    full->setAutoRepeat(false);
    connect(full,&QShortcut::activated,this,[this]{
        if(isFullScreen()) { if(wasMaximized) showMaximized(); else showNormal(); }
        else { wasMaximized=isMaximized(); showFullScreen(); }
    });
}

void Window::back()
{
    if(root->currentWidget()==table) {table->escape();return;}
    if(root->currentWidget()==gallery) { root->setCurrentIndex(0); return; }
    if(isFullScreen() && pages->currentIndex()==Home) { showNormal(); return; }
    pages->setCurrentIndex(pages->currentIndex()==Preview ? Setup : Home);
}

void Window::openSetup(bool single)
{
    solo=single;
    heading->setText(solo?"单人游戏":"同机多人");
    count->setVisible(!solo);
    opponent->setVisible(solo);
    pages->setCurrentIndex(Setup);
    refresh();
    names[0]->setFocus();
}

void Window::refresh()
{
    for(int i=1;i<4;++i) names[i]->setVisible(!solo && i<count->currentIndex()+2);
    const bool tybor=solo && opponent->currentIndex()>0;
    // Tybor has a fixed preset. Leave the editable deck and pace untouched.
    if(solo && !tybor && deck->currentIndex()==2) deck->setCurrentIndex(0);
    // Ranger is an expansion opponent. Hide the base preset for that pairing.
    if(auto* list=qobject_cast<QListView*>(deck->view())) list->setRowHidden(2,solo && !tybor);
    deck->setVisible(!tybor);
    pace->setVisible(!tybor && deck->currentIndex()!=2);
    notice->setText((tybor?opponent->currentIndex()>3:deck->currentIndex()==2)?
        "基础玩法 · 20 分收尾，先选起始牌再看目标。":tybor ? "Tybor 固定使用 Atlas 经典局，平分时玩家未获胜。" :
        "姓名留空将使用默认玩家名。");
}

void Window::preview()
{
    const int n=solo ? 1 : count->currentIndex()+2;
    std::vector<std::string> players;
    QStringList labels;
    for(int i=0;i<n;++i) {
        auto name=names[i]->text().simplified();
        if(name.isEmpty()) name=QString("玩家 %1").arg(i+1);
        if(labels.contains(name,Qt::CaseInsensitive)) {
            notice->setText("请为每位玩家使用不同的姓名。");
            names[i]->setFocus();
            return;
        }
        labels << name;
        players.push_back(name.toStdString());
    }
    auto rules=pace->currentIndex()?RuleConfig::quick():RuleConfig::classic();
    rules.atlas=deck->currentIndex()==1;
    if(solo && opponent->currentIndex() && opponent->currentIndex()<=3)
        rules=RuleConfig::tybor(static_cast<Opponent>(opponent->currentIndex()));
    if(solo && opponent->currentIndex()>3)
        rules=RuleConfig::foundation(static_cast<Opponent>(opponent->currentIndex()-3));
    else if(!(solo && opponent->currentIndex()) && deck->currentIndex()==2)
        rules=RuleConfig::foundation();
    pendingSeed=QRandomGenerator::global()->generate();
    pending=std::make_unique<Game>(players,pendingSeed,rules);
    const auto& game=*pending;
    QStringList lines;
    lines << (solo ? opponent->currentText() : count->currentText())
          << QString("%1   /   %2   /   %3 分收尾").arg(rules.base?"基础 102":rules.atlas?"Atlas 102":"Original 86",
             rules.regularRounds?"快速":"经典").arg(rules.scoreTarget(solo))
          << "营地分配";
    for(int i=0;i<n;++i) {
        const auto camp=QString::fromStdString(game.catalog().at(game.playerAt(i).camp).name);
        const auto shortName=summary->fontMetrics().elidedText(labels[i],Qt::ElideMiddle,135);
        lines << shortName+"   ·   "+camp;
    }
    summary->setToolTip(labels.join('\n'));
    if(!rules.base) lines << "公共目标";
    if(!rules.base) for(auto id:game.publicGoals()) {
        const auto& goal=game.objectivesTable().at(id);
        lines << QString::fromStdString(goal.name)+QString("   ·   %1 分 / 组").arg(goal.points);
    }
    summary->setText(lines.join('\n'));
    pages->setCurrentIndex(Preview);
}

bool Window::checkBoard(const QString& dir)
{
    pages->findChild<QPushButton*>("practice")->click();
    QApplication::processEvents();
    return root->currentWidget()==table && table->check(dir);
}

bool Window::checkCards(const QString& snapshots)
{
    pages->currentWidget()->findChild<QPushButton*>("gallery")->click();
    QApplication::processEvents();
    if(root->currentWidget()!=gallery || !gallery->check(snapshots)) return false;
    gallery->back->click();
    return root->currentIndex()==0;
}

bool Window::check(const QString& snapshots)
{
    auto click=[this](const char* id) {
        pages->currentWidget()->findChild<QPushButton*>(id)->click();
        QApplication::processEvents();
    };
    auto inspect=[&](Page expected, QString tag) {
        QApplication::processEvents();
        if(pages->currentIndex()!=expected || width()>1120 || height()>720) return false;
        if(!snapshots.isEmpty()) return grab()
            .save(QDir(snapshots).filePath(tag+".png"));
        return true;
    };
    if(!inspect(Home,"home")) return false;
    click("gallery");
    if(root->currentWidget()!=gallery) return false;
    gallery->back->click();
    click("solo");
    if(deck->currentIndex()!=2 || opponent->currentIndex()!=5) return false;
    deck->setCurrentIndex(0);
    opponent->setCurrentIndex(2);
    if(deck->isVisible() || !inspect(Setup,"solo")) return false;
    click("generate");
    if(!summary->text().contains("Atlas 102") || !inspect(Preview,"tybor")) return false;
    click("home");
    resize(860,600);
    click("local");
    if(deck->currentIndex()!=0 || !deck->isVisible()) return false;
    deck->setCurrentIndex(1);
    count->setCurrentIndex(2);
    pace->setCurrentIndex(1);
    if(!inspect(Setup,"local")) return false;
    names[0]->setText("林");
    names[1]->setText("林");
    click("generate");
    if(pages->currentIndex()!=Setup) return false;
    names[1]->setText("森林生态调查队第十二组野外记录员");
    click("generate");
    if(!inspect(Preview,"preview") || !summary->text().contains("12 分") ||
       !summary->text().contains("玩家 4")) return false;
    click("deal");
    click("back");
    click("back");
    click("guide");
    if(!inspect(Guide,"guide")) return false;
    click("back");
    if(!inspect(Home,"home-small") || size()!=QSize(860,600)) return false;
    click("solo");
    click("generate");
    click("play");
    return root->currentWidget()==table && !pending;
}


void Window::closeEvent(QCloseEvent* e)
{
    if(root->currentWidget()==table && !table->allowClose()) e->ignore();
    else e->accept();
}

bool Window::safety(const QString& dir)
{
    openSetup(true);
    for(int i=1;i<=6;++i) {
        opponent->setCurrentIndex(i);
        preview();
        if(!pending || int(pending->rules().opponent)!=(i-1)%3+1 || (i<=3?!pending->rules().atlas:!pending->rules().base) ||
           pending->rules().regularRounds || deck->isVisible() || pace->isVisible()) return false;
        back();
    }
    pages->setCurrentIndex(Home);
    pages->findChild<QPushButton*>("practice")->click();
    QApplication::processEvents();
    return table->checkSafety(dir);
}
