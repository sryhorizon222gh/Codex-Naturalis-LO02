#include "window.hpp"
#include <QApplication>
#include <QTimer>

int main(int argc, char** argv)
{
    QApplication app(argc,argv);
    Window window;
    if (app.arguments().contains("--check")) {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        QTimer::singleShot(50,&window,[&] {
            app.exit(window.check(app.arguments().value(2)) ? 0 : 1);
        });
    }
    window.show();
    return app.exec();
}
