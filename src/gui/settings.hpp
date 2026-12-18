#pragma once

#include <QDialog>
#include <functional>

namespace ui {

enum class Scale { Normal = 0, Big = 1, Huge = 2 };
enum class AnimSpeed { Off = 0, Fast = 1, Normal = 2, Slow = 3 };

struct Settings {
    Scale scale = Scale::Normal;
    AnimSpeed animSpeed = AnimSpeed::Normal;

    double scaleFactor() const;
    double animFactor() const;
};

Settings& settings();
int animMs(int baseMs);

void showSettingsDialog(QWidget* parent, std::function<void()> onChanged);

}  // namespace ui
