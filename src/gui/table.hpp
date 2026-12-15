#pragma once
#include "boardview.hpp"
#include <memory>
class QLabel;
class QPushButton;
class QStackedWidget;

class Table final : public QWidget {
public:
    Table();
    void start(std::unique_ptr<canopy::Game>,bool practice=false, unsigned seed=0);
    bool check(const QString& dir);
    void escape();
    bool allowClose();
    bool checkSafety(const QString&);
    static QString instructions();
    std::function<void()> home;
private:
    std::unique_ptr<canopy::Game> game;
    QStackedWidget* screens;
    BoardView* view;
    QLabel* marketLabels[2];
    QLabel *status,*hint,*resources,*targets,*marketTitle,*cover,*zoomLabel;
    QPushButton *flip,*rest,*resume,*fitButton;
    std::array<QPushButton*,3> hand;
    std::array<QPushButton*,6> market;
    int selected=-1;
    canopy::Side side=canopy::Side::Front;
    QString feedback;
    QWidget *opening,*overview,*goalsPage,*finishPage;
    QLabel *openingTitle,*publicNames,*observed,*botStats,*victory,*details,*goalTotal,*summaryLine;
    std::array<QPushButton*,2> camps,offers;
    std::array<QLabel*,3> initial,goalImages,goalNotes;
    std::array<QPushButton*,4> ranks;
    std::array<std::size_t,4> seats{};
    QPushButton *returnHome,*observeFit;
    QPushButton *confirm,*standings,*progress,*exitGame;
    BoardView* observer;
    bool openingPaused=false;
    int campChoice=-1,goalChoice=-1;
    QWidget *manual,*viewer,*prior;
    QLabel *enlarged,*legend,*hoverCard;
    QPushButton *again,*inspectButton,*helpButton;
    std::array<QPushButton*,7> sources;
    QPoint downAt;
    QPushButton* downButton=nullptr;
    bool moved=false;
    bool quickStart=false;
    unsigned currentSeed=0;
    bool eventFilter(QObject*,QEvent*) override;
    void buildReader();
    void inspect(int index);
    void guide();
    void dismissPreview();
    void replay();
    void buildPages();
    QLabel *starterHint;
    QLabel *goalHeading,*handHeading;
    QPushButton* openingInspect;
    void showOpening();
    void revealOpening(bool);
    void confirmOpening();
    void showStandings();
    void observe(std::size_t seat);
    void showGoals();
    void finish();
    void showBoard(bool reset);
    void advance();
    void choose(int index,canopy::Side face);
    void info(const canopy::Placement*);
    void place(canopy::Coord where);
    void draw(int slot);
    void pause(QString title);
};
