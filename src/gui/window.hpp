#pragma once
#include <QWidget>
class QStackedWidget;
#include "table.hpp"
class Gallery;
class QComboBox;
class QLineEdit;
class QLabel;

class Cover final : public QWidget {
public:
    using QWidget::QWidget;
    void paintEvent(QPaintEvent*) override;
};

class Window final : public QWidget {
public:
    Window();
    bool safety(const QString&);
    bool checkBoard(const QString& dir);
    bool checkCards(const QString& snapshots);
    bool check(const QString& snapshots);
private:
    enum Page { Home, Setup, Preview, Guide };
    QStackedWidget *root, *pages;
    Gallery* gallery;
    Table* table;
    std::unique_ptr<canopy::Game> pending;
    QComboBox *opponent, *count, *deck, *pace;
    QLineEdit* names[4]{};
    QLabel *heading, *notice, *summary;
    void closeEvent(QCloseEvent*) override;
    unsigned pendingSeed=0;
    bool solo = true;
    bool wasMaximized = false;
    void openSetup(bool single);
    void refresh();
    void preview();
    void back();
};
