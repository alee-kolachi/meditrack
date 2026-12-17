// ============================================================
//  MediTrack - desktop (Qt) version
// ============================================================
#include <QApplication>

#include "mainwindow.h"
#include "theme.h"

int main(int argc, char* argv[]) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName("MediTrack");
    QApplication::setOrganizationName("MediTrack");

    applyTheme(&app);

    MainWindow w;
    w.show();
    return app.exec();
}
