#include "MainWindow.h"
#include <QApplication>
#include <QFile>
#include <QSettings>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("SyncTalk");
    app.setApplicationName("SyncTalk");
    app.setStyle("Fusion");
    QFile style(":/synctalk.qss");
    if (style.open(QIODevice::ReadOnly)) {
        auto css = style.readAll();
        QFile dark(":/dark.qss");
        if (QSettings().value("dark", false).toBool() && dark.open(QIODevice::ReadOnly)) css += dark.readAll();
        app.setStyleSheet(QString::fromUtf8(css));
    }
    MainWindow window;
    window.show();
    return app.exec();
}

