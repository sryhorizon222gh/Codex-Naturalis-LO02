#pragma once

#include <QElapsedTimer>
#include <QPointF>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <functional>
#include <vector>

struct PawnEntry {
    int seat = 0;
    int color = 0;  // 0=red, 1=blue, 2=green, 3=yellow
    int score = 0;
    bool first = false;
    QString name;
};

class ScoreBoardWidget final : public QWidget {
public:
    explicit ScoreBoardWidget(QWidget* parent = nullptr);

    void setEntries(const std::vector<PawnEntry>& entries, bool animate = true);
    void snapAll();
    QSize sizeHint() const override { return {150, 290}; }
    std::function<void()> clicked;

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;

private:
    struct AnimState {
        int seat = 0;
        int color = 0;
        int fromScore = 0;
        int toScore = 0;
        int targetScore = 0;
        bool first = false;
        QString name;
        bool hopping = false;
        double progress = 1.0;
    };

    static QPointF trackOffset(int score);
    void stepAnimation();

    std::vector<AnimState> states_;
    QTimer timer_;
    QElapsedTimer clock_;
    int hopDurationMs_ = 160;
};
