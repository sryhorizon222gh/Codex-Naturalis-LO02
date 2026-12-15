#include "window.hpp"
#include <QApplication>
#include <QTimer>

int main(int argc, char** argv)
{
    QApplication app(argc,argv);
    Window window;
    const bool cards=app.arguments().contains("--cards");
    if (cards || app.arguments().contains("--check")) {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        QTimer::singleShot(50,&window,[&] {
            const auto dir=app.arguments().value(2);
            app.exit((cards ? window.checkCards(dir) : window.check(dir)) ? 0 : 1);
        });
    }
    window.show();
    return app.exec();
}
