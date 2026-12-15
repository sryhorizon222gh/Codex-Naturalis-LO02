#pragma once
#include "boardview.hpp"
#include <memory>
class QLabel;
class QPushButton;
class QStackedWidget;

class Table final : public QWidget {
public:
    Table();
    void start(std::unique_ptr<canopy::Game>);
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
    void showBoard(bool reset);
    void advance();
    void choose(int index,canopy::Side face);
    void info(const canopy::Placement*);
    void place(canopy::Coord where);
    void draw(int slot);
    void pause(QString title);
};
