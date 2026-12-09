#include "window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QSurfaceFormat>
#include <QTimer>
#include <iostream>

int main(int argc, char **argv) {
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setSamples(0);
    format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("Pulse Run â€” Project 7");
    QCoreApplication::setOrganizationName("CSCI1230-Heran");
    QCommandLineParser parser;
    parser.setApplicationDescription("Pulse Run / Ping Phong / Physics + Particles + HDR + Camera Paths");
    parser.addHelpOption();
    QCommandLineOption capture("capture-dir",
                               "Render deterministic test evidence to this directory, then exit.",
                               "directory");
    QCommandLineOption verify("verify-merge", "Verify P7 lifecycle and rendering.", "directory");
    parser.addOption(verify);
    parser.addOption(capture);
    parser.process(app);
    Window window;
    if (parser.isSet(verify) || parser.isSet(capture)) {
        window.viewport()->simulation.course = pulse::referenceCourse();
        window.viewport()->reset(pulse::Scenario::Runner);
        window.viewport()->audio.setOutputEnabled(false);
    }
    window.show();
    if (parser.isSet(verify))
        QTimer::singleShot(600, &window, [&] { app.exit(window.viewport()->verifyMerge(parser.value(verify)) ? 0 : 1); });
    else if (parser.isSet(capture))
        QTimer::singleShot(600, &window, [&] {
            const bool ok = window.captureSuite(parser.value(capture));
            std::cout << (ok ? "Capture suite passed" : "Capture suite FAILED") << std::endl;
            app.exit(ok ? 0 : 1);
        });
    const int result = app.exec();
    window.viewport()->finish();
    return result;
}
