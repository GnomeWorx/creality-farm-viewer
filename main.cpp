#include <QApplication>
#include <QPalette>
#include <QColor>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Creality Farm Viewer");

    // Dark theme palette
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x1a, 0x1a, 0x2e));
    pal.setColor(QPalette::WindowText, QColor(0xcc, 0xcc, 0xcc));
    pal.setColor(QPalette::Base, QColor(0x16, 0x21, 0x3e));
    pal.setColor(QPalette::Text, QColor(0xcc, 0xcc, 0xcc));
    pal.setColor(QPalette::Button, QColor(0x2a, 0x2a, 0x4a));
    pal.setColor(QPalette::ButtonText, QColor(0xcc, 0xcc, 0xcc));
    pal.setColor(QPalette::Highlight, QColor(0x00, 0xaa, 0xff));
    app.setPalette(pal);

    app.setStyleSheet(
        "QToolTip { background:#16213e; color:#ccc; border:1px solid #333; }"
    );

    MainWindow w;
    w.resize(1400, 700);
    w.show();

    return app.exec();
}
