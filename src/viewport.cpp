#include "viewport.h"
#include "course.h"
#include "context_cleanup.h"
#include "utils/graphicsmath.h"
#include <QFocusEvent>
#include <QKeyEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <glm/gtc/color_space.hpp>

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

void Viewport::advance() {
    const double elapsed = m_elapsed.nsecsElapsed() * 1e-9;
    m_elapsed.restart();
    advanceFrame(elapsed);
}

void Viewport::advanceFrame(double elapsed) {
    if (!paused && error.isEmpty()) {
        simulation.steering = (m_right ? 1.f : 0.f) - (m_left ? 1.f : 0.f);
        try {
            double simulationElapsed = elapsed;
            if (simulation.scenario == pulse::Scenario::Runner &&
                (m_preview || simulation.state == pulse::RunState::Playing)) {
                m_path.advance(static_cast<float>(std::min(elapsed, .25)), previewDuration);
                if (m_preview && m_path.followElapsed() >= CameraPath::handoffDuration) {
                    m_preview = false;
                    simulation.start();
                    m_clock.reset();
                    // Advance only the portion of this frame after the preview ended.
                    simulationElapsed = m_path.followElapsed() - CameraPath::handoffDuration;
                }
            }
            if (!m_preview) m_clock.advance(simulationElapsed, [this](float dt) { simulation.tick(dt); });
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
    constexpr float visualSpeedBlendDuration = .5f;
    if (!m_preview) return visualSpeed;
    const float blend = glm::smoothstep(0.f, visualSpeedBlendDuration, m_path.followElapsed());
    return GraphicsMath::mix(1.f, visualSpeed, blend);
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
        object.ctm = GraphicsMath::scale(GraphicsMath::translate(glm::mat4(1.f), position), scale);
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
    const float followBlend = m_preview ? m_path.handoffBlend() : 1.f;
    const float farTrackLimit = m_preview
        ? GraphicsMath::mix(std::max(100.f, -visualOffset(simulation.course.finishZ()) + 8.f * trackSpeed),
                            100.f, followBlend)
        : 100.f;
    for (std::size_t index = 0; index < simulation.world.boxes.size(); ++index) {
        const auto &box = simulation.world.boxes[index];
        const auto *glassTile = glass != glassEnd && glass->boxIndex == index ? &*glass++ : nullptr;
        if (simulation.runnerScene() && followBlend > 0.f) {
            if (visualOffset(box.center.z + box.halfSize.z) < -farTrackLimit ||
                (!m_preview && visualOffset(box.center.z - box.halfSize.z) > 18.f)) continue;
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
        m_renderer.distanceFade = runner ? (m_preview ? m_path.handoffBlend() : 1.f) : 0.f;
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
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font = painter.font();
    font.setPointSize(11);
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
