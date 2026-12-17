// ============================================================
//  MediTrack - desktop (Qt) version
// ============================================================
#include <QApplication>

#include "mainwindow.h"
#include "theme.h"

int main(int argc, char* argv[]) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    QApplication::setApplicationName("MediTrack");
    QApplication::setOrganizationName("MediTrack");

    applyTheme(&app);

    MainWindow w;
    w.show();
    return app.exec();
}
