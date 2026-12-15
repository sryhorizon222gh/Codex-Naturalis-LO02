#pragma once
#include "boardview.hpp"
#include <memory>
class QLabel;
class QPushButton;
class QStackedWidget;

class Table final : public QWidget {
public:
    Table();
    void start(std::unique_ptr<canopy::Game>,bool practice=false);
    bool check(const QString& dir);
    void escape();
    std::function<void()> home;
private:
    std::unique_ptr<canopy::Game> game;
    QStackedWidget* screens;
    BoardView* view;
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
    void buildPages();
    void showOpening();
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
