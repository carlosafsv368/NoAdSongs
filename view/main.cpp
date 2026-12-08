#include <QApplication>
#include "Controller.hpp"
#include "HomePage.hpp"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    Controller controller;
    HomePage homePage(controller);
    homePage.setWindowTitle("NoAdSongs");
    homePage.resize(800, 500);
    homePage.show();

    return app.exec();
}