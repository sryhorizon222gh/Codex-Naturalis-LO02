#pragma once

#include "core/game.hpp"
#include <QWidget>
#include <array>
#include <functional>

class QGridLayout;
class QLabel;
class QPushButton;

class FullTableView final : public QWidget {
public:
    explicit FullTableView(QWidget* parent = nullptr);

    void load(const canopy::Game& game, std::size_t viewerSeat, const std::array<int, 4>& colors);

    std::function<void(std::size_t)> inspectSeat;
    std::function<void()> closeView;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    struct SeatCard {
        QWidget* frame = nullptr;
        QLabel* header = nullptr;
        QLabel* token = nullptr;
        QLabel* firstBadge = nullptr;
        QLabel* preview = nullptr;
        QLabel* meta = nullptr;
        QPushButton* openBtn = nullptr;
    };

    QGridLayout* grid_ = nullptr;
    std::array<SeatCard, 4> cards_{};
    QLabel* title_ = nullptr;
};
