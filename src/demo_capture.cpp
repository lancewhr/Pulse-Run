#include "window.h"
#include "course.h"
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScrollArea>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

bool Window::recordPresentation(const QString &directory, const QString &encoder) {
    if (!m_view->initialized() || !QFile::exists(encoder)) return false;
    if (auto *panel = findChild<QScrollArea *>()) panel->hide();
    m_view->setFixedSize(1280, 720);
    adjustSize();
    const std::pair<const char *, float> clips[] = {
        {"gameplay", 42}, {"collision", 12}, {"collision_slow", 12},
        {"fall", 8}, {"settled", 12}, {"hdr_off", 8}, {"hdr_on", 8},
        {"exposure_1", 6}, {"exposure_3", 6}, {"exposure_2", 6},
        {"trail_normal", 4}, {"trail_slow", 6}, {"burst", 9},
        {"burst_only", 9}, {"emitter_off", 12}, {"rate_180", 8}, {"rate_360", 8}, {"lifecycle", 18}
    };
    for (const auto &[kind, seconds] : clips) {
        QFile cached(QDir(directory).filePath(QString::fromLatin1(kind) + ".json"));
        if (QFile::exists(QDir(directory).filePath(QString::fromLatin1(kind) + ".mp4")) && cached.open(QIODevice::ReadOnly) &&
            QJsonDocument::fromJson(cached.readAll()).object().value("success").toBool()) continue;
        std::cout << "Recording " << kind << " (" << seconds << "s)" << std::endl;
        if (!m_view->recordPresentationClip(directory, encoder, QString::fromLatin1(kind), seconds)) return false;
    }
    return true;
}

bool Viewport::recordPresentationClip(const QString &directory, const QString &encoder,
                                     const QString &kind, float seconds) {
    m_timer.stop();
    m_cleanCapture = true;
    QDir dir(directory);
    if (!dir.mkpath(".")) return false;
    using S = pulse::Scenario;
    simulation.parameters = pulse::Parameters{};
    toneMapping = true;
    exposure = 2;
    previewDuration = 8;
    const bool gameplay = kind == "gameplay";
    const bool collision = kind == "collision";
    const bool fall = kind == "fall";
    const bool lifecycle = kind == "lifecycle";
    const bool staticLighting = kind.startsWith("hdr_") || kind.startsWith("exposure_");
    const bool settled = kind == "settled";
    const bool slowCollision = kind == "collision_slow";
    const S scene = gameplay || collision || fall || lifecycle ? S::Runner :
                    slowCollision || settled ? S::SpikeImpact : S::TrailLab;
    reset(scene);
    if (gameplay) togglePause();
    else if (scene == S::Runner) simulation.start();
    if (slowCollision) {
        prepareCapture(scene, .65f);
        paused = false;
    }
    if (settled) prepareCapture(scene, 7.f);
    if (staticLighting) prepareCapture(scene, .8f);
    if (kind == "hdr_off") toneMapping = false;
    if (kind == "exposure_1") exposure = 1;
    if (kind == "exposure_3") exposure = 3;
    if (kind == "burst_only") simulation.parameters.trailEnabled = false;
    if (kind == "rate_360") simulation.parameters.emissionRate = 360;
    if (kind.startsWith("rate_")) {
        for (int i = 0; i < 48; ++i) simulation.tick(1.f / 120);
    }
    const float speed = slowCollision || kind == "trail_slow" ? .35f :
                        kind == "burst" || kind == "burst_only" ? .3f :
                        kind == "emitter_off" || kind.startsWith("rate_") ? .3f : 1.f;
    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(encoder, {"-y", "-loglevel", "error", "-f", "rawvideo", "-pixel_format", "rgb24",
                           "-video_size", "1280x720", "-framerate", "30", "-i", "pipe:0", "-an",
                           "-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-threads", "2",
                           "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709",
                           "-color_trc", "bt709", "-movflags", "+faststart", dir.filePath(kind + ".mp4")});
    if (!process.waitForStarted(10000)) return false;
    QFile pcm(dir.filePath(kind + ".pcm"));
    if (!pcm.open(QIODevice::WriteOnly)) { process.kill(); return false; }
    std::array<qint16, 1470 * 2> samples{};
    float previousTime = 0;
    float outcomeAt = -1;
    const int frames = qRound(seconds * 30);
    for (int frame = 0; frame < frames; ++frame) {
        const float time = frame / 30.f;
        if (lifecycle && (frame == 90 || frame == 150)) togglePause();
        if (lifecycle && frame == 330) reset(S::Runner);
        if (lifecycle && frame == 390) { previewDuration = 2; togglePause(); }
        if ((gameplay || collision || lifecycle) && simulation.state == pulse::RunState::Playing) {
            const auto &ball = simulation.world.bodies[0];
            const float target = collision && ball.position.z < -46.f ? 0.f : simulation.course.routeTarget(ball.position.z);
            const float lateralError = target - ball.position.x - ball.velocity.x / pulse::steeringDamping;
            m_left = lateralError < -.12f;
            m_right = lateralError > .12f;
        }
        if ((kind == "burst" || kind == "burst_only") &&
            (frame == 30 || frame == 120 || frame == 210)) burst();
        if (kind == "emitter_off" && frame == 120) simulation.parameters.trailEnabled = false;
        advanceFrame(speed / 30.0);
        if (outcomeAt < 0 && (simulation.state == pulse::RunState::Failed || simulation.state == pulse::RunState::Complete))
            outcomeAt = time;
        audio.render(samples.data(), 1470);
        if (pcm.write(reinterpret_cast<const char *>(samples.data()), sizeof(samples)) != sizeof(samples)) {
            process.kill(); return false;
        }
        repaint();
        QImage image = grabFramebuffer().scaled(1280, 720, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                           .convertToFormat(QImage::Format_RGB888);
        if (!error.isEmpty() || image.isNull() || process.write(reinterpret_cast<const char *>(image.constBits()),
                                                              image.sizeInBytes()) < 0) {
            process.kill(); return false;
        }
        while (process.bytesToWrite() > 8 * 1024 * 1024)
            if (!process.waitForBytesWritten(10000)) { process.kill(); return false; }
        if (frame == frames / 2) image.save(dir.filePath(kind + "_sample.png"));
        if (time - previousTime >= 10.f) {
            std::cout << "  " << kind.toStdString() << " " << time << "s" << std::endl;
            previousTime = time;
        }
    }
    process.closeWriteChannel();
    if (!process.waitForFinished(30000) || process.exitCode() != 0) {
        std::cerr << process.readAllStandardError().toStdString() << std::endl;
        return false;
    }
    bool valid = error.isEmpty();
    if (gameplay) valid = valid && simulation.state == pulse::RunState::Complete && audio.victoryPlays() > 0;
    if (collision) valid = valid && simulation.state == pulse::RunState::Failed && simulation.shatter.shattered();
    if (fall) valid = valid && simulation.state == pulse::RunState::Failed && !simulation.shatter.shattered();
    if (kind == "burst" || kind == "burst_only") valid = valid && simulation.manualBurstCount == 3;
    QJsonObject report{{"clip", kind}, {"frames", frames}, {"fps", 30}, {"width", 1280}, {"height", 720},
                       {"simulation_speed", speed}, {"state", static_cast<int>(simulation.state)},
                       {"outcome_seconds", outcomeAt}, {"shards", static_cast<int>(simulation.shatter.shards().size())},
                       {"manual_bursts", static_cast<int>(simulation.manualBurstCount)}, {"success", valid}};
    QFile manifest(dir.filePath(kind + ".json"));
    if (!manifest.open(QIODevice::WriteOnly)) return false;
    manifest.write(QJsonDocument(report).toJson());
    return valid;
}
