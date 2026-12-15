#pragma once
#include <QWidget>
class QStackedWidget;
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
    bool check(const QString& snapshots);
private:
    enum Page { Home, Setup, Preview, Guide };
    QStackedWidget* pages;
    QComboBox *opponent, *count, *deck, *pace;
    QLineEdit* names[4]{};
    QLabel *heading, *notice, *summary;
    bool solo = true;
    bool wasMaximized = false;
    void openSetup(bool single);
    void refresh();
    void preview();
    void back();
};
