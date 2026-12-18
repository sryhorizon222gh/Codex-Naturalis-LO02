#include "settings.hpp"
#include "assets.hpp"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <cmath>

namespace ui {

double Settings::scaleFactor() const
{
    switch (scale) {
    case Scale::Big: return 1.12;
    case Scale::Huge: return 1.24;
    default: return 1.0;
    }
}

double Settings::animFactor() const
{
    switch (animSpeed) {
    case AnimSpeed::Off: return 0.0;
    case AnimSpeed::Fast: return 0.55;
    case AnimSpeed::Slow: return 1.65;
    default: return 1.0;
    }
}

Settings& settings()
{
    static Settings instance;
    return instance;
}

int animMs(int baseMs)
{
    const double f = settings().animFactor();
    if (f <= 0.0) return 0;
    return std::max(16, static_cast<int>(std::lround(baseMs * f)));
}

void showSettingsDialog(QWidget* parent, std::function<void()> onChanged)
{
    QDialog dlg(parent);
    dlg.setWindowTitle("界面与动效设置");
    dlg.setModal(true);
    dlg.setMinimumWidth(420);
    dlg.setStyleSheet(R"(
        QDialog { background:#f7f1e0; color:#193f35; font:15px "Microsoft YaHei UI"; }
        QLabel#heading { font:bold 19px "Microsoft YaHei UI"; color:#164d40; }
        QLabel#sub { font:bold 14px "Microsoft YaHei UI"; color:#785129; }
        QPushButton { background:#fffaf0; border:2px solid #cbbd99; border-radius:8px;
                      padding:8px 10px; min-height:36px; font-size:14px; }
        QPushButton:hover { border-color:#89632d; background:#f0e4c6; }
        QPushButton:checked { background:#174f40; color:#fff5dc; border-color:#174f40; }
        QPushButton#close { background:#174f40; color:#fff5dc; border-color:#174f40; font-weight:bold; }
        QPushButton#close:hover { background:#286a55; }
    )");

    auto* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    auto* heading = new QLabel("设置  ·  Codex Naturalis");
    heading->setObjectName("heading");
    root->addWidget(heading);

    auto* scaleLabel = new QLabel("界面缩放（3 档）");
    scaleLabel->setObjectName("sub");
    root->addWidget(scaleLabel);

    auto* scaleRow = new QHBoxLayout;
    scaleRow->setSpacing(8);
    auto* scaleGroup = new QButtonGroup(&dlg);
    struct Option { const char* label; const char* icon; };
    const Option scaleOpts[]{
        {"标准", "normal_GUI_Icon.png"},
        {"较大", "big_GUI_Icon.png"},
        {"特大", "huge_GUI_Icon.png"},
    };
    for (int i = 0; i < 3; ++i) {
        auto* b = new QPushButton(scaleOpts[i].label);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        if (auto pix = art::iconPixmap(scaleOpts[i].icon); !pix.isNull()) {
            b->setIcon(QIcon(pix));
            b->setIconSize({22, 22});
        }
        b->setChecked(static_cast<int>(settings().scale) == i);
        scaleGroup->addButton(b, i);
        scaleRow->addWidget(b);
    }
    root->addLayout(scaleRow);

    auto* animLabel = new QLabel("动画速度（关闭后不影响任何规则结果）");
    animLabel->setObjectName("sub");
    root->addWidget(animLabel);

    auto* animRow = new QHBoxLayout;
    animRow->setSpacing(8);
    auto* animGroup = new QButtonGroup(&dlg);
    const Option animOpts[]{
        {"关闭", ""},
        {"快速", "fast_Animation_Speed_Icon.png"},
        {"标准", "normal_Animation_Speed_Icon.png"},
        {"舒缓", "slow_Animation_Speed_Icon.png"},
    };
    for (int i = 0; i < 4; ++i) {
        auto* b = new QPushButton(animOpts[i].label);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        if (animOpts[i].icon[0]) {
            if (auto pix = art::iconPixmap(animOpts[i].icon); !pix.isNull()) {
                b->setIcon(QIcon(pix));
                b->setIconSize({20, 20});
            }
        }
        b->setChecked(static_cast<int>(settings().animSpeed) == i);
        animGroup->addButton(b, i);
        animRow->addWidget(b);
    }
    root->addLayout(animRow);

    auto* note = new QLabel("快捷键：T 切换公共区 · M 全桌俯瞰 · F 翻面 · I 看牌 · 空格 适应全局 · F11 全屏");
    note->setWordWrap(true);
    note->setStyleSheet("font-size:12px; color:#577064;");
    root->addWidget(note);

    QObject::connect(scaleGroup, &QButtonGroup::idClicked, &dlg, [&](int id) {
        settings().scale = static_cast<Scale>(id);
        if (onChanged) onChanged();
    });
    QObject::connect(animGroup, &QButtonGroup::idClicked, &dlg, [&](int id) {
        settings().animSpeed = static_cast<AnimSpeed>(id);
        if (onChanged) onChanged();
    });

    auto* closeBtn = new QPushButton("完成");
    closeBtn->setObjectName("close");
    closeBtn->setCursor(Qt::PointingHandCursor);
    QObject::connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    root->addWidget(closeBtn);

    dlg.exec();
}

}  // namespace ui
