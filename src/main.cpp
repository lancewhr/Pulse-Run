#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QSurfaceFormat>

int main(int argc, char **argv) {
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setSamples(0);
    format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("Pulse Run, Project 7");
    QCoreApplication::setOrganizationName("CSCI1230-Heran-Qianmo");
    QCommandLineParser parser;
    parser.setApplicationDescription("Pulse Run / Ping Phong / Physics + Particles + HDR + Camera Paths");
    parser.addHelpOption();

    parser.process(app);
    Window window;
    window.show();
    const int result = app.exec();
    window.viewport()->finish();
    return result;
}
