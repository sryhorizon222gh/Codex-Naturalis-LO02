#pragma once
#include "core/cards.hpp"
#include <QWidget>
class QComboBox;
class QPushButton;
class QListWidget;
class QLabel;
class Canvas;

class Gallery final : public QWidget {
public:
    explicit Gallery(QWidget* parent=nullptr);
    QPushButton* back;
    bool check(const QString& snapshots);
private:
    canopy::Catalog catalog=canopy::makeCatalog();
    QComboBox *deck,*mode,*category;
    QListWidget* list;
    Canvas* canvas;
    QLabel *caption,*detail,*legend;
    QPushButton* flip;
    bool reversed=false;
    void rebuild();
    void refresh();
    void step(int delta);
};
