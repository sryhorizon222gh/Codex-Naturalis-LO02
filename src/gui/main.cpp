#include "window.hpp"
#include "settings.hpp"
#include <QApplication>
#include <QTimer>

int main(int argc, char** argv)
{
    QApplication app(argc,argv);
    Window window;
    const bool cards=app.arguments().contains("--cards");
    const bool board=app.arguments().contains("--board");
    const bool safety=app.arguments().contains("--safety");
    if (safety || board || cards || app.arguments().contains("--check")) {
        ui::settings().animSpeed = ui::AnimSpeed::Off;
        window.setAttribute(Qt::WA_DontShowOnScreen);
        QTimer::singleShot(50,&window,[&] {
            const auto dir=app.arguments().value(2);
            app.exit((safety ? window.safety(dir) : board ? window.checkBoard(dir) : cards ? window.checkCards(dir) : window.check(dir)) ? 0 : 1);
        });
    }
    window.show();
    return app.exec();
}
