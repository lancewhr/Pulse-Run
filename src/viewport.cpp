#include "viewport.h"
#include "course.h"
#include "context_cleanup.h"
#include <QFocusEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSlider>
#include <algorithm>
#include <cmath>
#include <glm/gtc/color_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {

constexpr QRgb courseAccent = 0xffe396da;
const glm::vec3 playerColor = glm::convertSRGBToLinear(glm::vec3(0xa8, 0x2f, 0x94) / 255.f);

}

Viewport::Viewport(QWidget *parent) : QOpenGLWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(560, 480);
    simulation.reset(pulse::Scenario::Runner);
    connect(&m_timer, &QTimer::timeout, this, &Viewport::advance);
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.start(16);
    m_elapsed.start();
    m_fpsClock.start();
}

Viewport::~Viewport() {
    QObject::disconnect(m_contextCleanup);
    finish();
}

void Viewport::finish() {
    if (!m_initialized || !isValid())
        return;
    audio.reset();
    makeCurrent();
    m_hdr.release();
    m_particles.finish();
    m_renderer.finish();
    doneCurrent();
    m_initialized = false;
}

void Viewport::initializeGL() {
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        error = "GLEW initialization failed.";
        return;
    }
    while (glGetError() != GL_NO_ERROR) {
    }
    try {
        m_renderer.initialize();
        m_particles.initialize();
        m_hdr.initialize();
        m_initialized = true;
    } catch (const std::exception &e) {
        error = QString::fromUtf8(e.what());
    }
    m_contextCleanup = connectContextCleanup(this, [this] { finish(); });
    updateCamera();
}

void Viewport::reset(pulse::Scenario s) {
    audio.reset();
    simulation.reset(s);
    m_path.stop();
    m_preview = false;
    m_clock.reset();
    m_elapsed.restart();
    paused = false;
    m_left = m_right = false;
    update();
    emit statsChanged();
}

void Viewport::playtestCourse(const pulse::Course &course) {
    simulation.course = course;
    reset(pulse::Scenario::Runner);
    simulation.start();
    audio.sync(true, simulation.state, false, false);
    m_elapsed.restart();
    emit statsChanged();
    update();
}

void Viewport::togglePause() {
    if (simulation.state == pulse::RunState::Failed || simulation.state == pulse::RunState::Complete) {
        reset(simulation.scenario);
        return;
    }
    if (simulation.state == pulse::RunState::Ready && !m_preview) {
        m_path.start(CameraPathPreset::Course, simulation.course.finishZ() - pulse::gateZ(pulse::defaultFinishRow));
        m_preview = true;
    }
    else
        paused = !paused;
    m_clock.reset();
    m_elapsed.restart();
    audio.sync(simulation.scenario == pulse::Scenario::Runner, simulation.state, m_preview, paused);
    emit statsChanged();
    update();
}

void Viewport::burst() {
    simulation.triggerBurst();
    update();
    emit statsChanged();
}

void Viewport::prepareCapture(pulse::Scenario s, float seconds) {
    reset(s);
    simulation.start();
    const int steps = static_cast<int>(std::lround(seconds * 120));
    for (int i = 0; i < steps; ++i)
        simulation.tick(1.f / 120);
    paused = true;
    m_clock.reset();
    updateCamera();
    repaint();
}

void Viewport::advance() {
    const double elapsed = m_elapsed.nsecsElapsed() * 1e-9;
    m_elapsed.restart();
    advanceFrame(elapsed);
}

void Viewport::advanceFrame(double elapsed) {
    if (!paused && error.isEmpty()) {
        simulation.steering = (m_right ? 1.f : 0.f) - (m_left ? 1.f : 0.f);
        try {
            if (simulation.scenario == pulse::Scenario::Runner &&
                (m_preview || simulation.state == pulse::RunState::Playing)) {
                m_path.advance(static_cast<float>(std::min(elapsed, .25)), previewDuration);
                if (m_preview && m_path.followElapsed() >= CameraPath::handoffDuration) {
                    m_preview = false;
                    simulation.start();
                    m_clock.reset();
                }
            }
            if (!m_preview) m_clock.advance(elapsed, [this](float dt) { simulation.tick(dt); });
        } catch (const std::exception &e) {
            error = QString::fromUtf8(e.what());
            paused = true;
        }
    }
    audio.sync(simulation.scenario == pulse::Scenario::Runner, simulation.state, m_preview, paused);
    update();
    emit statsChanged();
}

void Viewport::updateCamera() {
    SceneCameraData data{};
    if (simulation.runnerScene()) {
        auto player = simulation.world.bodies[0].position;
        player.y = .4501f;
        CameraPose pose{player + glm::vec3(0, 6, 10), player + glm::vec3(0, .25f, -4)};
        if (m_path.state() != CameraPath::State::Idle) pose = m_path.pose(player);
        data.pos = glm::vec4(pose.position, 1);
        data.look = glm::vec4(pose.target - pose.position, 0);
    } else {
        const auto target = simulation.focus();
        const glm::vec3 offset = simulation.runnerStyle() ? glm::vec3(6, 5, 8) : glm::vec3(9, 7, 12);
        data.pos = glm::vec4(target + offset, 1);
        data.look = glm::vec4(-offset, 0);
    }
    data.up = {0, 1, 0, 0};
    data.heightAngle = simulation.scenario == pulse::Scenario::Runner ? glm::radians(40.f) : .78f;
    m_camera.setData(data);
    m_camera.setProjection(width(), height(), .1f, 500);

}

float Viewport::trackVisualSpeed() const {
    if (simulation.scenario != pulse::Scenario::Runner) return 1.f;
    return m_preview ? glm::mix(1.f, visualSpeed, m_path.handoffBlend()) : visualSpeed;
}

RenderData Viewport::scene() const {
    static const glm::vec3 tileColor = glm::convertSRGBToLinear(glm::vec3(0x85, 0x6a, 0x8f) / 255.f);
    static const glm::vec3 glassColor = glm::convertSRGBToLinear(glm::vec3(.47f, .75f, .94f));
    static const glm::vec3 glassRim = glm::convertSRGBToLinear(glm::vec3(.65f, .9f, 1.f));
    static const glm::vec3 laneEdgeColor = glm::convertSRGBToLinear(glm::vec3(0x2b, 0x20, 0x33) / 255.f);
    static const glm::vec3 finishGateColor = glm::convertSRGBToLinear(glm::vec3(0x74, 0x55, 0x80) / 255.f);
    static const glm::vec3 fixedObstacleColor = glm::convertSRGBToLinear(glm::vec3(0x00, 0xdd, 0xff) / 255.f);
    static const glm::vec3 movingObstacleColor = glm::convertSRGBToLinear(glm::vec3(0xff, 0x45, 0x8f) / 255.f);
    static const glm::vec3 laneEdgeGlowColor = glm::convertSRGBToLinear(glm::vec3(0xa7, 0x69, 0xb8) / 255.f);
    static const glm::vec3 finishGateGlowColor = glm::convertSRGBToLinear(glm::vec3(0xe3, 0x96, 0xda) / 255.f);
    constexpr float laneEdgeGlowStrength = 2.8f;
    constexpr float finishGateGlowStrength = 2.1f;
    const bool runner = simulation.runnerStyle();
    const float trackSpeed = trackVisualSpeed();
    const bool stretchTrack = trackSpeed > 1.f;
    const float runnerZ = simulation.runnerScene() ? simulation.world.bodies.front().position.z : 0.f;
    auto visualOffset = [&](float worldZ) {
        const float offset = worldZ - runnerZ;
        if (!stretchTrack) return offset;
        // Keep the contact area at 1× and ease toward the selected longitudinal scale.
        constexpr float contactDistance = 2.f;
        constexpr float transition = 4.f;
        const float distance = std::max(0.f, std::abs(offset) - contactDistance);
        const float ramp = std::min(distance, transition);
        const float extra = (trackSpeed - 1.f) * (.5f * ramp * ramp / transition + distance - ramp);
        return offset + std::copysign(extra, offset);
    };
    RenderData data{};
    data.globalData.ka = runner ? .42f : .7f;
    data.globalData.kd = .8f;
    data.globalData.ks = .35f;
    SceneLightData key{};
    key.type = LightType::LIGHT_DIRECTIONAL;
    key.dir = {-1, -2, -1, 0};
    key.intensity = runner ? 2.25f : 3.5f;
    key.color = {1, .96f, .91f, 1};
    data.lights.push_back(key);
    SceneLightData fill{};
    fill.type = LightType::LIGHT_DIRECTIONAL;
    fill.dir = {1, -.7f, 1, 0};
    fill.intensity = runner ? 1.05f : 1.8f;
    fill.color = {.3f, .55f, .85f, 1};
    data.lights.push_back(fill);
    SceneLightData head{};
    head.type = LightType::LIGHT_POINT;
    const auto focus = simulation.focus();
    head.pos = glm::vec4(focus + glm::vec3(0, 3, 2), 1);
    head.color = {1, .72f, .45f, 1};
    head.intensity = 90.f;
    data.lights.push_back(head);
    auto shape = [&](PrimitiveType type, glm::vec3 position, glm::vec3 scale, glm::vec3 color,
                     bool bright = false, glm::vec3 emissive = glm::vec3(0.f)) {
        if (stretchTrack && type != PrimitiveType::PRIMITIVE_SPHERE) {
            // Map both edges to keep neighboring tiles and their trim aligned.
            const float nearEdge = visualOffset(position.z - scale.z * .5f);
            const float farEdge = visualOffset(position.z + scale.z * .5f);
            position.z = runnerZ + (nearEdge + farEdge) * .5f;
            scale.z = farEdge - nearEdge;
        }
        RenderShapeData object{};
        object.primitive.type = type;
        object.ctm = glm::translate(glm::mat4(1), position) * glm::scale(glm::mat4(1), scale);
        auto &material = object.primitive.material;
        material.cAmbient = glm::vec4(color * (bright ? 1.4f : .32f), 1);
        material.cDiffuse = glm::vec4(color, 1);
        material.cSpecular = bright ? glm::vec4(.3f) : glm::vec4(.12f);
        material.cEmissive = glm::vec4(emissive, 0.f);
        material.shininess = 40;
        data.shapes.push_back(object);
    };
    auto glass = simulation.glassTiles().begin();
    const auto glassEnd = simulation.glassTiles().end();
    for (std::size_t index = 0; index < simulation.world.boxes.size(); ++index) {
        const auto &box = simulation.world.boxes[index];
        const auto *glassTile = glass != glassEnd && glass->boxIndex == index ? &*glass++ : nullptr;
        if (simulation.runnerScene() && !m_preview) {
            if (visualOffset(box.center.z - box.halfSize.z) > 18.f ||
                visualOffset(box.center.z + box.halfSize.z) < -100.f) continue;
        }
        if (glassTile) {
            constexpr float glassFallPlaybackRate = 2.4f;
            const float t = glassTile->fallTime.value_or(0.f) * glassFallPlaybackRate;
            if (t >= 1.2f) continue;
            const glm::vec3 center = box.center + glm::vec3(0, box.halfSize.y - .045f - 5.5f * t * t, 0);
            shape(PrimitiveType::PRIMITIVE_CUBE, center, {box.halfSize.x * 2, .09f, box.halfSize.z * 2},
                  glassColor, true, glassColor * .2f);
            for (float side : {-1.f, 1.f}) {
                const glm::vec3 rimOffset(side * (box.halfSize.x - .035f), .048f, 0.f);
                shape(PrimitiveType::PRIMITIVE_CUBE, center + rimOffset,
                      {.045f, .018f, box.halfSize.z * 2}, glassRim, true, glassRim * 1.5f);
            }
            continue;
        }
        const bool trackTile = runner && !box.lethal;
        glm::vec3 color = box.color;
        if (trackTile)
            color = tileColor;
        else if (runner)
            color = box.amplitude.x != 0.f ? movingObstacleColor : fixedObstacleColor;
        const auto type = runner && box.lethal ? PrimitiveType::PRIMITIVE_SPIKED_CUBE
                                              : PrimitiveType::PRIMITIVE_CUBE;
        shape(type, box.center, box.halfSize * 2.f, color);
        if (trackTile) {
            for (float side : {-1.f, 1.f})
                shape(PrimitiveType::PRIMITIVE_CUBE,
                      box.center +
                          glm::vec3(side * (box.halfSize.x - .035f), box.halfSize.y + .012f, 0),
                      {.045f, .025f, box.halfSize.z * 2.f}, laneEdgeColor, true,
                      laneEdgeGlowColor * laneEdgeGlowStrength);
        }
    }
    for (const auto &body : simulation.world.bodies) {
        if (runner && simulation.shatter.shattered()) continue;
        shape(PrimitiveType::PRIMITIVE_SPHERE, body.position, glm::vec3(body.radius * 2.5),
              runner ? playerColor : body.color);
    }
    if (!runner) {
        for (int i = -5; i <= 5; ++i) {
            shape(PrimitiveType::PRIMITIVE_CUBE, {static_cast<float>(i), -.09f, 0},
                  {.012f, .012f, 12}, {.14f, .28f, .4f}, true);
            shape(PrimitiveType::PRIMITIVE_CUBE, {0, -.09f, static_cast<float>(i)},
                  {12, .012f, .012f}, {.14f, .28f, .4f}, true);
        }
    } else if (simulation.scenario == pulse::Scenario::Runner) {
        const float finishZ = simulation.course.finishZ();
        shape(PrimitiveType::PRIMITIVE_CUBE, {0, .025f, finishZ}, {6, .035f, .2f}, finishGateColor,
              true, finishGateGlowColor * finishGateGlowStrength);
        for (float x : {-3.2f, 3.2f})
            shape(PrimitiveType::PRIMITIVE_CUBE, {x, 1, finishZ}, {.12f, 2, .12f}, finishGateColor,
                  true, finishGateGlowColor * finishGateGlowStrength);
    }
    return data;
}

void Viewport::paintGL() {
    if (m_initialized) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        const auto ratio = devicePixelRatioF();
        const int outputWidth = qRound(width() * ratio);
        const int outputHeight = qRound(height() * ratio);
        const bool runner = simulation.runnerStyle();
        const glm::vec3 background = runner ? glm::vec3(.00627274f, .00399033f, .01149735f)
                                            : glm::vec3(.018f, .028f, .055f);
        glClearColor(background.r, background.g, background.b, 1);
        const double scale = std::min({1.0, 1920.0 / (width() * ratio), 1080.0 / (height() * ratio)});
        if (!m_hdr.begin(qRound(width() * ratio * scale), qRound(height() * ratio * scale))) {
            error = "HDR framebuffer unavailable";
            glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
            hud();
            return;
        }
        updateCamera();
        m_renderer.distanceFade = runner && !m_preview;
        m_renderer.setScene(scene());
        m_renderer.draw(m_camera, 18, 28);
        m_renderer.drawShatter(m_camera, simulation.shatter, playerColor);
        m_particles.draw(m_camera, simulation.particles);
        m_hdr.present(defaultFramebufferObject(), toneMapping, exposure, outputWidth, outputHeight, runner);
        if (simulation.scenario == pulse::Scenario::Runner) {
            constexpr GLfloat trackColor[] = {89.f / 255.f, 71.f / 255.f, 80.f / 255.f, 1.f};
            const GLfloat progressColor[] = {qRed(courseAccent) / 255.f, qGreen(courseAccent) / 255.f,
                                             qBlue(courseAccent) / 255.f, 1.f};
            const int barHeight = std::min(outputHeight, qRound(10 * ratio));
            const int barY = outputHeight - barHeight;
            const int progressWidth = qRound(outputWidth * simulation.progress());
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, barY, outputWidth, barHeight);
            glClearBufferfv(GL_COLOR, 0, trackColor);
            glScissor(0, barY, progressWidth, barHeight);
            glClearBufferfv(GL_COLOR, 0, progressColor);
            glDisable(GL_SCISSOR_TEST);
        }
        const GLenum glError = glGetError();
        if (glError != GL_NO_ERROR && error.isEmpty())
            error = QString("OpenGL error: %1").arg(glError);
    }
    hud();
    ++m_frameCount;
    if (m_fpsClock.elapsed() >= 500) {
        fps = m_frameCount * 1000.f / m_fpsClock.elapsed();
        m_frameCount = 0;
        m_fpsClock.restart();
    }
}

void Viewport::hud() {
    if (m_cleanCapture) return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font("Segoe UI", 11);
    if (simulation.scenario != pulse::Scenario::Runner) {
        painter.fillRect(QRect(0, 0, width(), 82), QColor(6, 12, 24, 215));
        painter.setPen(QColor("#dbeaff"));
        font.setBold(true);
        painter.setFont(font);
        painter.drawText(22, 29, QString::fromUtf8(pulse::Simulation::name(simulation.scenario)));
        font.setBold(false);
        font.setPointSize(10);
        painter.setFont(font);
        painter.setPen(QColor("#8ca9c9"));
        const auto resting = std::count_if(simulation.shatter.shards().begin(), simulation.shatter.shards().end(),
                                           [](const auto &shard) { return shard.sleeping; });
        painter.drawText(22, 54,
                         QString("t = %1 s    particles %2 / %3    shards %4    resting %5")
                             .arg(simulation.visualTime, 0, 'f', 2)
                             .arg(simulation.particles.particles().size())
                             .arg(simulation.particles.capacity())
                             .arg(simulation.shatter.shards().size())
                             .arg(resting));
        if (simulation.scenario == pulse::Scenario::TrailLab) {
            painter.setPen(QColor("#efb1ff"));
            painter.drawText(22, 74, simulation.state == pulse::RunState::Playing
                ? QString("B: PARTICLE BURST    Bursts: %1").arg(simulation.manualBurstCount)
                : QString("R: REPLAY PARTICLE SHOWCASE"));
        }
    }
    QString state;
    if (!error.isEmpty())
        state = error;
    else if (m_preview)
        state = paused ? "PREVIEW PAUSED / SPACE TO RESUME" : "COURSE PREVIEW";
    else if (simulation.state == pulse::RunState::Ready)
        state = "PRESS SPACE TO START";
    else if (simulation.state == pulse::RunState::Failed)
        state = "RUN ENDED  /  R TO RETRY";
    else if (simulation.state == pulse::RunState::Complete)
        state = simulation.scenario == pulse::Scenario::Runner ? "COURSE COMPLETE  /  R TO REPLAY"
                                                               : "DEMO COMPLETE  /  R TO REPLAY";
    else if (paused)
        state = "PAUSED  /  SPACE TO RESUME";
    if (!state.isEmpty()) {
        painter.fillRect(QRect(0, height() - 68, width(), 68), QColor(6, 12, 24, 225));
        font.setPointSize(13);
        font.setBold(true);
        painter.setFont(font);
        const QColor stateColor = simulation.scenario == pulse::Scenario::Runner
                                      ? QColor::fromRgb(courseAccent) : QColor("#61e5e2");
        painter.setPen(error.isEmpty() ? stateColor : QColor("#ff7f8b"));
        painter.drawText(QRect(15, height() - 65, width() - 30, 60),
                         Qt::AlignCenter | Qt::TextWordWrap, state);
    }
}

void Viewport::resizeGL(int, int) { updateCamera(); }

void Viewport::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_A || e->key() == Qt::Key_Left)
        m_left = true;
    else if (e->key() == Qt::Key_D || e->key() == Qt::Key_Right)
        m_right = true;
    else if (e->key() == Qt::Key_Space && !e->isAutoRepeat())
        togglePause();
    else if (e->key() == Qt::Key_R && !e->isAutoRepeat())
        reset(simulation.scenario);
    else if (e->key() == Qt::Key_B && !e->isAutoRepeat())
        burst();
    else
        QOpenGLWidget::keyPressEvent(e);
}

void Viewport::keyReleaseEvent(QKeyEvent *e) {
    if (e->isAutoRepeat())
        return;
    if (e->key() == Qt::Key_A || e->key() == Qt::Key_Left)
        m_left = false;
    else if (e->key() == Qt::Key_D || e->key() == Qt::Key_Right)
        m_right = false;
}

void Viewport::focusOutEvent(QFocusEvent *e) {
    m_left = m_right = false;
    QOpenGLWidget::focusOutEvent(e);
}

bool Viewport::verifyMerge(const QString &directory) {
    m_timer.stop();
    QDir dir(directory);
    if (!dir.mkpath(".") || !m_initialized) return false;
    QJsonObject report;
    bool ok = true;
    auto check = [&](const char *name, bool result) { report[name] = result; ok = result && ok; };
    auto capture = [&](const char *name) { repaint(); check(name, grabFramebuffer().save(dir.filePath(QString(name) + ".png"))); };
    reset(pulse::Scenario::Runner); togglePause();
    const int previewCaptureFrames = qRound(previewDuration * 30.f);
    bool previewFacesTrack = true;
    auto checkPreviewDirection = [&] {
        const auto pose = m_path.pose(simulation.world.bodies[0].position);
        previewFacesTrack = previewFacesTrack && pose.target.z < pose.position.z;
    };
    for (int i = 0; i < previewCaptureFrames; ++i) {
        advanceFrame(1.0 / 60);
        checkPreviewDirection();
    }
    check("preview_holds_player", m_preview && simulation.world.bodies[0].position.z == 2);
    check("visual_speed_starts_preview_at_1x", trackVisualSpeed() == 1.f);
    check("audio_silent_during_preview", audio.mode() == GameAudio::Mode::Silent);
    capture("preview");
    togglePause();
    const auto frozen = m_path.pose(simulation.world.bodies[0].position);
    advanceFrame(.2);
    check("preview_pause", paused && m_path.pose(simulation.world.bodies[0].position).position == frozen.position);
    togglePause();
    bool sawVisualSpeedBlend = false;
    for (int i = previewCaptureFrames; i < static_cast<int>(std::ceil((previewDuration + 2.f) * 60)); ++i) {
        advanceFrame(1.0 / 60);
        checkPreviewDirection();
        const float speed = trackVisualSpeed();
        if (m_preview && speed > 1.f && speed < visualSpeed) sawVisualSpeedBlend = true;
    }
    check("visual_speed_blends_before_run", sawVisualSpeedBlend && !m_preview && trackVisualSpeed() == visualSpeed);
    check("preview_never_turns_backwards", previewFacesTrack);
    check("handoff_starts_game", !m_preview && simulation.state == pulse::RunState::Playing);
    check("audio_music_starts_with_ball", audio.mode() == GameAudio::Mode::Music);
    capture("gameplay");
    report["msaa_samples"] = m_hdr.samples();
    check("hdr_multisample_antialiasing", m_hdr.samples() > 1);
    check("fixed_forward_speed", std::abs(simulation.world.bodies[0].velocity.z + simulation.course.forwardSpeed()) < .001f);
    check("course_interface", window()->grab().save(dir.filePath("course_interface.png")));
    const auto follow = m_path.pose(simulation.world.bodies[0].position);
    check("camera_directly_behind", std::abs(follow.position.x - simulation.world.bodies[0].position.x) < .0001f);
    const auto position = simulation.world.bodies[0].position;
    togglePause(); advanceFrame(.2);
    check("game_pause", simulation.world.bodies[0].position == position);
    check("audio_pauses_with_game", audio.paused());
    const auto visualCheckTime = simulation.world.time;
    auto *speedSlider = window()->findChild<QSlider *>("visualSpeedSlider");
    check("visual_speed_slider_range_and_default", speedSlider && speedSlider->minimum() == 10 &&
          speedSlider->maximum() == 20 && speedSlider->value() == 15 && visualSpeed == 1.5f);
    if (speedSlider) {
        const int previousValue = speedSlider->value();
        const auto defaultFrame = grabFramebuffer();
        speedSlider->setValue(10);
        const bool standardSpeed = visualSpeed == 1.f;
        const auto standardFrame = grabFramebuffer();
        speedSlider->setValue(20);
        const bool fastestSpeed = visualSpeed == 2.f;
        const auto fastestFrame = grabFramebuffer();
        check("visual_speed_changes_gameplay_view", standardSpeed && fastestSpeed && !defaultFrame.isNull() &&
              !standardFrame.isNull() && !fastestFrame.isNull() && standardFrame != defaultFrame &&
              defaultFrame != fastestFrame && standardFrame != fastestFrame);
        speedSlider->setValue(previousValue);
    }
    check("visual_speed_leaves_run_and_audio_untouched", simulation.world.time == visualCheckTime &&
          simulation.world.bodies.front().position == position && audio.paused());
    const float captureExposure = exposure;
    toneMapping = true; exposure = 0; capture("zero_exposure");
    exposure = captureExposure; capture("hdr");
    makeCurrent(); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    m_hdr.begin(qRound(width() * devicePixelRatioF()), qRound(height() * devicePixelRatioF()));
    updateCamera(); m_renderer.setScene(scene()); m_renderer.draw(m_camera, 18, 28);
    const auto peak = m_hdr.readBrightestPixel();
    check("hdr_preserves_values_above_one", std::max({peak.r, peak.g, peak.b}) > 1.f);
    report["peak_linear_rgb"] = QString("%1 %2 %3").arg(peak.r).arg(peak.g).arg(peak.b);
    m_hdr.present(defaultFramebufferObject(), true, exposure); doneCurrent();
    toneMapping = false; capture("ldr"); toneMapping = true;
    reset(pulse::Scenario::Runner);
    check("reset_clears_preview_and_particles", !m_preview && simulation.particles.particles().empty() && m_path.state() == CameraPath::State::Idle);
    simulation.start();
    QElapsedTimer timer; timer.start();
    for (int frame = 0; frame < 90; ++frame) {
        simulation.tick(1.f/120); simulation.tick(1.f/120);
        const auto frameImage = grabFramebuffer();
        if (frameImage.isNull()) ok = false;
        makeCurrent(); glFinish(); doneCurrent();
    }
    report["gameplay_update_and_render_fps"] = 90000.0 / std::max<qint64>(1, timer.elapsed());
    check("meets_24fps_local", report["gameplay_update_and_render_fps"].toDouble() >= 24.0);
    reset(pulse::Scenario::Runner); simulation.start();
    for (int i = 0; i < 3600 && simulation.state == pulse::RunState::Playing; ++i) {
        const auto &b = simulation.world.bodies[0];
        const float error = simulation.course.routeTarget(b.position.z) - b.position.x - b.velocity.x / pulse::steeringDamping;
        m_left = error < -.12f;
        m_right = error > .12f;
        advanceFrame(1.0 / 60);
        if (i == 620) capture("local_combo");
        if (i == 700) capture("cliff_combo");
        if (i == 820) capture("sweeper_approach");
        if (i == 1090) capture("cliff_mover");
        if (i == 1300) capture("late_course");
    }
    m_left = m_right = false;
    check("full_course_complete", simulation.state == pulse::RunState::Complete && simulation.progress() == 1);
    check("audio_victory_at_finish", audio.mode() == GameAudio::Mode::Victory);
    const auto victoryCount = audio.victoryPlays();
    audio.sync(true, simulation.state, false, false);
    check("audio_victory_plays_once", audio.victoryPlays() == victoryCount);
    capture("complete");
    const auto terminal = simulation.world.bodies[0].position;
    simulation.tick(.01f);
    check("terminal_player_stable", simulation.world.bodies[0].position == terminal);
    reset(pulse::Scenario::Runner); simulation.start();
    audio.sync(true, simulation.state, false, false);
    for (int i = 0; i < 1300 && simulation.state == pulse::RunState::Playing; ++i) simulation.tick(1.f/120);
    check("no_input_fails", simulation.state == pulse::RunState::Failed);
    audio.sync(true, simulation.state, false, false);
    check("audio_failure_on_cliff", audio.mode() == GameAudio::Mode::Failure);
    capture("failure");
    reset(pulse::Scenario::Runner); simulation.start();
    audio.sync(true, simulation.state, false, false);
    simulation.world.bodies[0].position = {-2, .4501f, pulse::rowZ(18) + 1.2f};
    for (int i = 0; i < 60 && simulation.state == pulse::RunState::Playing; ++i)
        simulation.tick(1.f / 120);
    check("hazard_emits_impact_particles", simulation.state == pulse::RunState::Failed &&
          simulation.impactCount == 1 && !simulation.particles.particles().empty());
    const auto failureCount = audio.failurePlays();
    audio.sync(true, simulation.state, false, false);
    audio.sync(true, simulation.state, false, false);
    check("audio_collision_failure_once", audio.mode() == GameAudio::Mode::Failure && audio.failurePlays() == failureCount + 1);
    check("hazard_shatters_ball", simulation.shatter.shattered() && !simulation.shatter.shards().empty());
    bool intactBallVisible = false;
    for (const auto &object : scene().shapes)
        intactBallVisible = intactBallVisible || object.primitive.type == PrimitiveType::PRIMITIVE_SPHERE;
    check("shatter_hides_intact_ball", !intactBallVisible);
    capture("shatter_impact");
    paused = true;
    const auto debrisPosition = simulation.shatter.shards().front().position;
    advanceFrame(.2);
    check("shatter_pause", simulation.shatter.shards().front().position == debrisPosition);
    paused = false;
    for (int i = 0; i < 10; ++i) simulation.tick(1.f / 120);
    capture("collision_flash");
    for (int i = 0; i < 26; ++i) simulation.tick(1.f / 120);
    capture("collision_sparks");
    for (int i = 0; i < 36; ++i) simulation.tick(1.f / 120);
    capture("shatter_falling");
    timer.restart();
    for (int frame = 0; frame < 90; ++frame) {
        simulation.tick(1.f / 120); simulation.tick(1.f / 120);
        if (grabFramebuffer().isNull()) ok = false;
        makeCurrent(); glFinish(); doneCurrent();
    }
    report["shatter_update_and_render_fps"] = 90000.0 / std::max<qint64>(1, timer.elapsed());
    check("shatter_meets_24fps_local", report["shatter_update_and_render_fps"].toDouble() >= 24.0);
    for (int i = 0; i < 540; ++i) simulation.tick(1.f / 120);
    bool debrisResting = false;
    for (const auto &shard : simulation.shatter.shards()) debrisResting = debrisResting || shard.sleeping;
    check("shatter_lands_on_course", debrisResting && simulation.shatter.shattered());
    capture("shatter_settled");
    reset(pulse::Scenario::TrailLab);
    auto visibleSupport = [&] {
        const auto player = simulation.world.bodies[0].position;
        for (const auto &object : scene().shapes) {
            if (object.primitive.type != PrimitiveType::PRIMITIVE_CUBE) continue;
            const glm::vec3 center(object.ctm[3]);
            const float top = center.y + std::abs(object.ctm[1][1]) * .5f;
            if (std::abs(top) < .01f &&
                std::abs(player.x - center.x) <= std::abs(object.ctm[0][0]) * .5f &&
                std::abs(player.z - center.z) <= std::abs(object.ctm[2][2]) * .5f) return true;
        }
        return false;
    };
    for (int i = 0; i < 378; ++i) simulation.tick(1.f / 120);
    check("trail_road_visible_near_end", simulation.state == pulse::RunState::Playing && visibleSupport());
    capture("trail_near_end");
    for (int i = 0; i < 240; ++i) simulation.tick(1.f / 120);
    check("trail_road_visible_after_completion", simulation.state == pulse::RunState::Complete && visibleSupport());
    capture("trail_complete");
    reset(pulse::Scenario::Runner);
    check("restart_ready", simulation.state == pulse::RunState::Ready && simulation.world.time == 0);
    check("restart_restores_ball", !simulation.shatter.shattered() && simulation.shatter.shards().empty());
    check("audio_reset_is_silent", audio.mode() == GameAudio::Mode::Silent);
    check("no_gl_errors", error.isEmpty());
    report["success"] = ok;
    QFile file(dir.filePath("merge_report.json"));
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(QJsonDocument(report).toJson()); return ok;
}
