#include "core/game.hpp"
#include "window.hpp"
#include "assets.hpp"
#include "gallery.hpp"
#include "online.hpp"
#include "settings.hpp"
#include <algorithm>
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
    setWindowTitle("Codex Naturalis  ·  V2.0");
    resize(1120,720);
    setMinimumSize(860,600);
    applySettings();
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
    table->onSettingsChanged=[this]{applySettings();};
    online=new OnlinePage;
    root->addWidget(online);
    online->onBackHome=[this]{pages->setCurrentIndex(Home);root->setCurrentIndex(0);};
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
        box->setContentsMargins(42,16,42,16);
        box->setSpacing(7);
        box->addStretch();
        label(box,caption,"kicker");
        return box;
    };
    auto* menu=page("01    /    CODEX NATURALIS");
    label(menu,"Codex Naturalis","title");
    label(menu,"选择游戏方式，预览本局的起始牌与目标。","hint");
    menu->addSpacing(6);
    connect(button(menu,"棋盘练习     →","practice"),&QPushButton::clicked,this,[this]{
        root->setCurrentWidget(table);
        const auto seed=QRandomGenerator::global()->generate();
        table->start(std::make_unique<Game>(std::vector<std::string>{"玩家"},seed,RuleConfig::foundation(Opponent::Standard)),true,seed);
    });
    connect(button(menu,"单人游戏     →","solo"),&QPushButton::clicked,this,[this]{openSetup(true);});
    connect(button(menu,"同机多人     ·     2–4 人","local"),&QPushButton::clicked,this,[this]{openSetup(false);});
    connect(button(menu,"联机大厅     ·     2–4 人","online"),&QPushButton::clicked,this,[this]{
        root->setCurrentWidget(online);
    });
    connect(button(menu,"卡牌图鉴     ·     102 张","gallery"),&QPushButton::clicked,this,[this]{
        root->setCurrentWidget(gallery);
        gallery->back->setFocus();
    });
    connect(button(menu,"玩法指南","guide"),&QPushButton::clicked,this,[this]{pages->setCurrentIndex(Guide);});
    auto* cfgBtn=button(menu,"界面与动效设置","settings");
    if(auto pix=art::iconPixmap("settings_Icon.png"); !pix.isNull()) {
        cfgBtn->setIcon(QIcon(pix)); cfgBtn->setIconSize({18,18});
    }
    connect(cfgBtn,&QPushButton::clicked,this,[this]{
        ui::showSettingsDialog(this,[this]{ applySettings(); table->applySettings(); });
    });
    connect(button(menu,"退出游戏","exit"),&QPushButton::clicked,this,&QWidget::close);
    menu->addSpacing(6);
    label(menu,"V2.0     ·     F11 全屏","version");
    label(menu,"练习自动开局。采用官方基础 102 张牌组。","hint");
    menu->addStretch();

    auto* setup=page("02    /    CODEX NATURALIS");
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
    opponent=combo({"Tybor    ·    简单","Tybor    ·    标准","Tybor    ·    困难"},"对手");
    opponent->setCurrentIndex(1);
    for(auto* c : {count,opponent})
        connect(c,&QComboBox::currentIndexChanged,this,&Window::refresh);
    notice=label(setup,"","notice");
    connect(button(setup,"生成开局预览     →","generate"),&QPushButton::clicked,this,&Window::preview);
    auto addBack=[&](QVBoxLayout* l) {
        connect(button(l,"←   返回","back"),&QPushButton::clicked,this,&Window::back);
        l->addStretch();
    };
    addBack(setup);

    auto* result=page("03    /    CODEX NATURALIS");
    label(result,"开局预览","title");
    summary=label(result,"","summary");
    result->setSpacing(5);
    label(result,"下一步由每位玩家分别选择起始牌与秘密目标。","hint");
    connect(button(result,"开始对局     →","play"),&QPushButton::clicked,this,[this]{
        if(!pending) return;
        root->setCurrentWidget(table);
        table->start(std::move(pending),false,pendingSeed);
    });
    connect(button(result,"重新发牌","deal"),&QPushButton::clicked,this,&Window::preview);
    connect(button(result,"返回主菜单","home"),&QPushButton::clicked,this,[this]{pages->setCurrentIndex(Home);});
    addBack(result);

    auto* help=page("04    /    CODEX NATURALIS");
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
    if(root->currentWidget()==online) {online->escape();return;}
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
    notice->setText(solo ? "官方基础 102 张 · 20 分收尾，平分时 Tybor 获胜。"
                         : "官方基础 102 张 · 20 分收尾，先选起始牌再看目标。");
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
    const auto rules=solo ? RuleConfig::foundation(static_cast<Opponent>(opponent->currentIndex()))
                          : RuleConfig::foundation();
    pendingSeed=QRandomGenerator::global()->generate();
    pending=std::make_unique<Game>(players,pendingSeed,rules);
    const auto& game=*pending;
    QStringList lines;
    lines << (solo ? opponent->currentText() : count->currentText())
          << QString("官方基础 102   /   %1 分收尾").arg(rules.scoreTarget())
          << "起始牌分配";
    for(int i=0;i<n;++i) {
        const auto camp=QString::fromStdString(game.catalog().at(game.playerAt(i).camp).name);
        const auto shortName=summary->fontMetrics().elidedText(labels[i],Qt::ElideMiddle,135);
        lines << shortName+"   ·   "+camp;
    }
    summary->setToolTip(labels.join('\n'));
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
    if(opponent->currentIndex()!=1 || opponent->count()!=3) return false;
    opponent->setCurrentIndex(2);
    if(!inspect(Setup,"solo")) return false;
    click("generate");
    if(!summary->text().contains("官方基础 102") || !inspect(Preview,"tybor")) return false;
    click("home");
    resize(860,600);
    click("local");
    count->setCurrentIndex(2);
    if(!inspect(Setup,"local")) return false;
    names[0]->setText("林");
    names[1]->setText("林");
    click("generate");
    if(pages->currentIndex()!=Setup) return false;
    names[1]->setText("森林生态调查队第十二组野外记录员");
    click("generate");
    if(!inspect(Preview,"preview") || !summary->text().contains("20 分") ||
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
    if(root->currentWidget()==table && !table->allowClose()) { e->ignore(); return; }
    if(root->currentWidget()==online && !online->allowClose()) { e->ignore(); return; }
    online->shutdown();
    e->accept();
}

bool Window::safety(const QString& dir)
{
    openSetup(true);
    for(int i=0;i<3;++i) {
        opponent->setCurrentIndex(i);
        preview();
        if(!pending || int(pending->rules().opponent)!=i) return false;
        back();
    }
    pages->setCurrentIndex(Home);
    pages->findChild<QPushButton*>("practice")->click();
    QApplication::processEvents();
    return table->checkSafety(dir);
}

void Window::applySettings()
{
    const double s=ui::settings().scaleFactor();
    const int basePx=std::clamp(int(16*s),15,20);
    const int titlePx=std::clamp(int(32*s),28,38);
    const int hintPx=std::clamp(int(14*s),13,17);
    setStyleSheet(QString(R"(
        QWidget {color:#193f35; font:%1px "Microsoft YaHei UI";}
        QStackedWidget {background:#f7f1e0;}
        QLabel#kicker {font:bold 12px Georgia; letter-spacing:2px; color:#865d2b;}
        QLabel#title {font:bold %2px "Microsoft YaHei UI";}
        QLabel#hint {font-size:%3px; color:#577064;}
        QLabel#version {font:13px Georgia; color:#765934;}
        QLabel#notice {font-size:%3px; color:#92451d;}
        QPushButton,QComboBox,QLineEdit {background:#fffaf0; border:1px solid #cbbd99;
            padding:7px 13px; min-height:22px; border-radius:6px;}
        QPushButton {min-height:31px; text-align:left; padding-left:18px;}
        QPushButton:hover,QPushButton:focus,QLineEdit:focus,QComboBox:focus {background:#f0e4c6; border-color:#89632d;}
        QPushButton#practice,QPushButton#play,QPushButton#generate {background:#174f40;color:#fff5dc;border-color:#174f40;}
        QPushButton#practice:hover,QPushButton#play:hover,QPushButton#generate:hover {background:#286a55;}
        QPushButton#back,QPushButton#exit,QPushButton#home {border:none;background:transparent; min-height:20px; padding:5px; color:#745326;}
        QPushButton#back:hover,QPushButton#exit:hover,QPushButton#home:hover {background:#ebdfc1;}
        QComboBox:disabled {color:#6b766e; background:#eee8d9;}
    )").arg(basePx).arg(titlePx).arg(hintPx));
}
