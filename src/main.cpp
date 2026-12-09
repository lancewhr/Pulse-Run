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
    QCommandLineOption record("record-dir",
                              "Render deterministic animation frames to this directory, then exit.",
                              "directory");
    QCommandLineOption verify("verify-merge", "Verify P7 lifecycle and rendering.", "directory");
    QCommandLineOption demo("demo-dir", "Export presentation footage and synchronized PCM audio.", "directory");
    QCommandLineOption encoder("encoder", "FFmpeg executable for presentation export.", "path");
    parser.addOption(demo);
    parser.addOption(encoder);
    parser.addOption(verify);
    parser.addOption(capture);
    parser.addOption(record);
    parser.process(app);
    Window window;
    if (parser.isSet(verify) || parser.isSet(capture) || parser.isSet(record) || parser.isSet(demo)) {
        window.viewport()->simulation.course = pulse::referenceCourse();
        window.viewport()->reset(pulse::Scenario::Runner);
        window.viewport()->audio.setOutputEnabled(false);
    }
    window.show();
    if (parser.isSet(demo))
        QTimer::singleShot(600, &window, [&] {
            app.exit(window.recordPresentation(parser.value(demo), parser.value(encoder)) ? 0 : 1);
        });
    else if (parser.isSet(verify))
        QTimer::singleShot(600, &window, [&] { app.exit(window.viewport()->verifyMerge(parser.value(verify)) ? 0 : 1); });
    else if (parser.isSet(capture))
        QTimer::singleShot(600, &window, [&] {
            const bool ok = window.captureSuite(parser.value(capture));
            std::cout << (ok ? "Capture suite passed" : "Capture suite FAILED") << std::endl;
            app.exit(ok ? 0 : 1);
        });
    else if (parser.isSet(record))
        QTimer::singleShot(600, &window, [&] {
            const bool ok = window.recordSuite(parser.value(record));
            std::cout << (ok ? "Animation capture passed" : "Animation capture FAILED")
                      << std::endl;
            app.exit(ok ? 0 : 1);
        });
    const int result = app.exec();
    window.viewport()->finish();
    return result;
}
