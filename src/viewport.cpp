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
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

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

Viewport::~Viewport() { finish(); }

void Viewport::finish() {
    if (!m_initialized || !isValid())
        return;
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
    connectContextCleanup(this, [this] { finish(); });
    updateCamera();
}

void Viewport::reset(pulse::Scenario s) {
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

void Viewport::togglePause() {
    if (simulation.state == pulse::RunState::Failed || simulation.state == pulse::RunState::Complete) {
        reset(simulation.scenario);
        return;
    }
    if (simulation.state == pulse::RunState::Ready && !m_preview) {
        m_path.start(CameraPathPreset::Course);
        m_preview = true;
    }
    else
        paused = !paused;
    m_clock.reset();
    m_elapsed.restart();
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
                if (m_preview && m_path.followElapsed() >= 1.5f) {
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
    update();
    emit statsChanged();
}

void Viewport::updateCamera() {
    SceneCameraData data{};
    if (simulation.scenario == pulse::Scenario::Runner) {
        auto player = simulation.world.bodies[0].position;
        player.y = .4501f;
        CameraPose pose{player + glm::vec3(0, 6, 10), player + glm::vec3(0, .25f, -4)};
        if (m_path.state() != CameraPath::State::Idle) pose = m_path.pose(player);
        data.pos = glm::vec4(pose.position, 1);
        data.look = glm::vec4(pose.target - pose.position, 0);
    } else {
        const auto target = simulation.focus();
        const glm::vec3 offset(9, 7, 12);
        data.pos = glm::vec4(target + offset, 1);
        data.look = glm::vec4(-offset, 0);
    }
    data.up = {0, 1, 0, 0};
    data.heightAngle = .78f;
    m_camera.setData(data);
    m_camera.setProjection(width(), height(), .1f, 500);

}

RenderData Viewport::scene() const {
    RenderData data{};
    data.globalData.ka = .7f;
    data.globalData.kd = .8f;
    data.globalData.ks = .35f;
    SceneLightData key{};
    key.type = LightType::LIGHT_DIRECTIONAL;
    key.dir = {-1, -2, -1, 0};
    key.intensity = 3.5f;
    key.color = {1, .96f, .91f, 1};
    data.lights.push_back(key);
    SceneLightData fill{};
    fill.type = LightType::LIGHT_DIRECTIONAL;
    fill.dir = {1, -.7f, 1, 0};
    fill.intensity = 1.8f;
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
                     bool bright = false) {
        RenderShapeData object{};
        object.primitive.type = type;
        object.ctm = glm::translate(glm::mat4(1), position) * glm::scale(glm::mat4(1), scale);
        auto &material = object.primitive.material;
        material.cAmbient = glm::vec4(color * (bright ? 1.4f : .32f), 1);
        material.cDiffuse = glm::vec4(color, 1);
        material.cSpecular = bright ? glm::vec4(.3f) : glm::vec4(.12f);
        material.shininess = 40;
        data.shapes.push_back(object);
    };
    for (const auto &box : simulation.world.boxes) {
        if (simulation.scenario == pulse::Scenario::Runner && !m_preview) {
            const float relativeZ = box.center.z - simulation.world.bodies[0].position.z;
            if (relativeZ > 18.f || relativeZ < -100.f) continue;
        }
        shape(PrimitiveType::PRIMITIVE_CUBE, box.center, box.halfSize * 2.f, box.color);
        if (!box.lethal && simulation.scenario == pulse::Scenario::Runner) {
            for (float side : {-1.f, 1.f})
                shape(PrimitiveType::PRIMITIVE_CUBE,
                      box.center +
                          glm::vec3(side * (box.halfSize.x - .035f), box.halfSize.y + .012f, 0),
                      {.045f, .025f, box.halfSize.z * 2.f}, {.02f, .55f, .8f}, true);
        }
    }
    for (const auto &body : simulation.world.bodies) {
        shape(PrimitiveType::PRIMITIVE_SPHERE, body.position, glm::vec3(body.radius * 2),
              body.color);
    }
    if (simulation.scenario != pulse::Scenario::Runner) {
        for (int i = -5; i <= 5; ++i) {
            shape(PrimitiveType::PRIMITIVE_CUBE, {static_cast<float>(i), -.09f, 0},
                  {.012f, .012f, 12}, {.14f, .28f, .4f}, true);
            shape(PrimitiveType::PRIMITIVE_CUBE, {0, -.09f, static_cast<float>(i)},
                  {12, .012f, .012f}, {.14f, .28f, .4f}, true);
        }
    } else {
        shape(PrimitiveType::PRIMITIVE_CUBE, {0, .025f, pulse::finishZ}, {6, .035f, .2f}, {.25f, 1, .65f},
              true);
        for (float x : {-3.2f, 3.2f})
            shape(PrimitiveType::PRIMITIVE_CUBE, {x, 1, pulse::finishZ}, {.12f, 2, .12f}, {.25f, 1, .65f},
                  true);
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
        glViewport(0, 0, static_cast<int>(width() * ratio), static_cast<int>(height() * ratio));
        glClearColor(.018f, .028f, .055f, 1);
        const double scale = std::min({1.0, 1280.0 / (width() * ratio), 720.0 / (height() * ratio)});
        if (!m_hdr.begin(qRound(width() * ratio * scale), qRound(height() * ratio * scale))) {
            error = "HDR framebuffer unavailable";
            glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
            hud();
            return;
        }
        updateCamera();
        m_renderer.distanceFade = simulation.scenario == pulse::Scenario::Runner && !m_preview;
        m_renderer.setScene(scene());
        m_renderer.draw(m_camera, 18, 28);
        m_particles.draw(m_camera, simulation.particles);
        m_hdr.present(defaultFramebufferObject(), toneMapping, exposure, qRound(width() * ratio), qRound(height() * ratio));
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
    painter.fillRect(QRect(0, 0, width(), 82), QColor(6, 12, 24, 215));
    painter.setPen(QColor("#dbeaff"));
    QFont font("Segoe UI", 11);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(22, 29, QString::fromUtf8(pulse::Simulation::name(simulation.scenario)));
    font.setBold(false);
    font.setPointSize(10);
    painter.setFont(font);
    painter.setPen(QColor("#8ca9c9"));
    painter.drawText(22, 54,
                     QString("t = %1 s    particles %2 / %3    substeps %4     Progress " + QString::number(simulation.progress() * 100, 'f', 0) + "%")
                         .arg(simulation.visualTime, 0, 'f', 2)
                         .arg(simulation.particles.particles().size())
                         .arg(simulation.particles.capacity())
                         .arg(simulation.world.lastSubsteps));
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
        state = "COURSE COMPLETE  /  R TO REPLAY";
    else if (paused)
        state = "PAUSED  /  SPACE TO RESUME";
    if (!state.isEmpty()) {
        painter.fillRect(QRect(0, height() - 68, width(), 68), QColor(6, 12, 24, 225));
        font.setPointSize(13);
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(error.isEmpty() ? QColor("#61e5e2") : QColor("#ff7f8b"));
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
    for (int i = 0; i < 180; ++i) advanceFrame(1.0 / 60);
    check("preview_holds_player", m_preview && simulation.world.bodies[0].position.z == 2);
    capture("preview");
    togglePause();
    const auto frozen = m_path.pose(simulation.world.bodies[0].position);
    advanceFrame(.2);
    check("preview_pause", paused && m_path.pose(simulation.world.bodies[0].position).position == frozen.position);
    togglePause();
    for (int i = 0; i < static_cast<int>(std::ceil((previewDuration + 2.f) * 60)) - 180; ++i)
        advanceFrame(1.0 / 60);
    check("handoff_starts_game", !m_preview && simulation.state == pulse::RunState::Playing);
    capture("gameplay");
    check("fixed_forward_speed", std::abs(simulation.world.bodies[0].velocity.z + pulse::runnerSpeed) < .001f);
    check("course_interface", window()->grab().save(dir.filePath("course_interface.png")));
    const auto follow = m_path.pose(simulation.world.bodies[0].position);
    check("camera_directly_behind", std::abs(follow.position.x - simulation.world.bodies[0].position.x) < .0001f);
    const auto position = simulation.world.bodies[0].position;
    togglePause(); advanceFrame(.2);
    check("game_pause", simulation.world.bodies[0].position == position);
    toneMapping = true; exposure = 0; capture("zero_exposure");
    exposure = 1.2f; capture("hdr");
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
        const float error = pulse::routeTarget(b.position.z) - b.position.x - b.velocity.x / pulse::steeringDamping;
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
    capture("complete");
    const auto terminal = simulation.world.bodies[0].position;
    simulation.tick(.01f);
    check("terminal_player_stable", simulation.world.bodies[0].position == terminal);
    reset(pulse::Scenario::Runner); simulation.start();
    for (int i = 0; i < 1300 && simulation.state == pulse::RunState::Playing; ++i) simulation.tick(1.f/120);
    check("no_input_fails", simulation.state == pulse::RunState::Failed);
    capture("failure"); reset(pulse::Scenario::Runner);
    check("restart_ready", simulation.state == pulse::RunState::Ready && simulation.world.time == 0);
    check("no_gl_errors", error.isEmpty());
    report["success"] = ok;
    QFile file(dir.filePath("merge_report.json"));
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(QJsonDocument(report).toJson()); return ok;
}
