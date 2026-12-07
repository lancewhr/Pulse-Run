#include "window.h"
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollArea>
#include <QSpinBox>
#include <QTextStream>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <functional>

Window::Window() {
    setWindowTitle("Pulse Run | Project 7 - Ping Phong");
    resize(1260, 860);
    auto *root = new QWidget;
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_view = new Viewport;
    layout->addWidget(m_view, 1);
    auto *panel = new QWidget;
    panel->setFixedWidth(336);
    auto *controls = new QVBoxLayout(panel);
    controls->setContentsMargins(12, 12, 12, 12);
    controls->setSpacing(8);
    auto *title = new QLabel("PULSE RUN");
    QFont titleFont = title->font();
    titleFont.setPointSize(12);
    titleFont.setBold(true);
    title->setFont(titleFont);
    controls->addWidget(title);
    auto *subtitle = new QLabel("PROJECT 7 / PING PHONG\nHeran Wang + Qianmo Qin");
    controls->addWidget(subtitle);
    m_scenario = new QComboBox;
    for (int i = 0; i < 9; ++i)
        m_scenario->addItem(
            QString::fromUtf8(pulse::Simulation::name(static_cast<pulse::Scenario>(i))));
    controls->addWidget(m_scenario);
    m_description = new QLabel;
    m_description->setWordWrap(true);
    m_description->setMinimumHeight(74);
    controls->addWidget(m_description);
    auto *buttons = new QHBoxLayout;
    m_play = new QPushButton("Start");
    auto *reset = new QPushButton("Reset");
    auto *burst = new QPushButton("Burst");
    buttons->addWidget(m_play);
    buttons->addWidget(reset);
    buttons->addWidget(burst);
    controls->addLayout(buttons);
    connect(m_play, &QPushButton::clicked, this, [this] {
        m_view->togglePause();
        m_view->setFocus();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        m_view->reset(static_cast<pulse::Scenario>(m_scenario->currentIndex()));
        m_view->setFocus();
    });
    connect(burst, &QPushButton::clicked, this, [this] {
        m_view->burst();
        m_view->setFocus();
    });
    auto *form = new QFormLayout;
    form->setVerticalSpacing(7);
    controls->addLayout(form);
    auto addDouble = [&](const QString &label, float value, double low, double high, double step,
                         const std::function<void(float)> &changed) {
        auto *spin = new QDoubleSpinBox;
        spin->setRange(low, high);
        spin->setSingleStep(step);
        spin->setDecimals(step < 1 ? 2 : 0);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
                [changed](double v) { changed(static_cast<float>(v)); });
        return spin;
    };
    auto resetPhysical = [this] {
        m_view->reset(static_cast<pulse::Scenario>(m_scenario->currentIndex()));
    };
    auto *hdr = new QCheckBox("HDR tone mapping");
    hdr->setChecked(true);
    controls->addWidget(hdr);
    connect(hdr, &QCheckBox::toggled, this, [this](bool v) { m_view->toneMapping = v; m_view->update(); });
    addDouble("Exposure", m_view->exposure, 0, 5, .1, [this](float v) { m_view->exposure = v; m_view->update(); });
    addDouble("Preview seconds", m_view->previewDuration, 2, 20, .5, [this](float v) { m_view->previewDuration = v; });
    auto *mass = addDouble("Demo mass (kg)", 1, .1, 10, .1, [this, resetPhysical](float v) {
        m_view->simulation.parameters.mass = v;
        resetPhysical();
    });
    auto *gravity = addDouble("Demo gravity (m/s^2)", 9.81, 0, 30, .5, [this, resetPhysical](float v) {
        m_view->simulation.parameters.gravity = v;
        resetPhysical();
    });
    auto *restitution = addDouble("Demo restitution", .65, 0, 1, .05, [this, resetPhysical](float v) {
        m_view->simulation.parameters.restitution = v;
        resetPhysical();
    });
    auto *force = addDouble("Demo force (N)", 8, 0, 40, 1, [this, resetPhysical](float v) {
        m_view->simulation.parameters.force = v;
        resetPhysical();
    });
    const std::array<QDoubleSpinBox *, 4> demoPhysics{mass, gravity, restitution, force};
    for (auto *control : demoPhysics) {
        form->setRowVisible(control, false);
        control->setEnabled(false);
        control->setToolTip("Physics demonstrations only. The playable course uses fixed physics.");
    }
    const auto &parameters = m_view->simulation.parameters;
    addDouble("Emission / second", parameters.emissionRate, 0, 3000, 30,
              [this](float v) { m_view->simulation.parameters.emissionRate = v; });
    addDouble("Particle lifetime (s)", parameters.lifetime, .1, 5, .1,
              [this](float v) { m_view->simulation.parameters.lifetime = v; });
    addDouble("Particle speed", parameters.particleSpeed, 0, 20, .5,
              [this](float v) { m_view->simulation.parameters.particleSpeed = v; });
    auto *seed = new QSpinBox;
    seed->setRange(0, 2147483647);
    seed->setValue(static_cast<int>(parameters.seed));
    seed->setKeyboardTracking(false);
    form->addRow("Random seed", seed);
    connect(seed, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        m_view->simulation.parameters.seed = static_cast<std::uint32_t>(v);
        m_view->reset(m_view->simulation.scenario);
    });
    auto *limit = new QSpinBox;
    limit->setRange(0, 20000);
    limit->setSingleStep(500);
    limit->setValue(static_cast<int>(parameters.particleLimit));
    limit->setKeyboardTracking(false);
    form->addRow("Particle limit", limit);
    connect(limit, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        m_view->simulation.parameters.particleLimit = static_cast<std::size_t>(v);
        m_view->simulation.particles.setCapacity(static_cast<std::size_t>(v));
    });
    auto *trail = new QCheckBox("Enable continuous emitters");
    trail->setChecked(true);
    controls->addWidget(trail);
    connect(trail, &QCheckBox::toggled, this,
            [this](bool value) { m_view->simulation.parameters.trailEnabled = value; });
    auto *note = new QLabel("Random seed changes reset the scene.\nParticle settings affect new "
                            "particles.\nClick the viewport before keyboard controls.");
    note->setWordWrap(true);
    controls->addWidget(note);
    m_stats = new QLabel;
    m_stats->setWordWrap(true);
    m_stats->setFrameStyle(QFrame::StyledPanel);
    m_stats->setMargin(8);
    controls->addWidget(m_stats);
    auto *save = new QPushButton("Save viewport snapshot");
    controls->addWidget(save);
    connect(save, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getSaveFileName(this, "Save viewport snapshot", QString(),
                                                       "PNG image (*.png)");
        if (!file.isEmpty())
            m_view->grabFramebuffer().save(file);
    });
    controls->addStretch();
    auto *scroll = new QScrollArea;
    scroll->setWidget(panel);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(354);
    layout->insertWidget(0, scroll);
    setCentralWidget(root);
    connect(m_scenario, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, demoPhysics, form](int i) {
        for (auto *control : demoPhysics) {
            form->setRowVisible(control, i != 0);
            control->setEnabled(i != 0);
        }
        m_view->reset(static_cast<pulse::Scenario>(i));
        m_view->setFocus();
        updateStats();
    });
    connect(m_view, &Viewport::statsChanged, this, [this] { updateStats(); });
    updateStats();
}

void Window::updateStats() {
    const auto &s = m_view->simulation;
    m_description->setText(QString::fromUtf8(pulse::Simulation::description(s.scenario)));
    const bool ready = s.state == pulse::RunState::Ready;
    m_play->setText(ready && !m_view->previewing() ? "Start" : m_view->paused ? "Resume" : "Pause");
    QString text =
        QString("%1 FPS  |  120 Hz physics\nTime %2 s  |  Impacts %3\nParticles %4  |  Dropped %5")
            .arg(m_view->fps, 0, 'f', 0)
            .arg(s.visualTime, 0, 'f', 2)
            .arg(s.impactCount)
            .arg(s.particles.particles().size())
            .arg(s.particles.dropped());
    if (!s.world.bodies.empty()) {
        const auto &b = s.world.bodies[0];
        text += QString("\nPosition  %1, %2, %3\nVelocity  %4, %5, %6")
                    .arg(b.position.x, 0, 'f', 2)
                    .arg(b.position.y, 0, 'f', 2)
                    .arg(b.position.z, 0, 'f', 2)
                    .arg(b.velocity.x, 0, 'f', 2)
                    .arg(b.velocity.y, 0, 'f', 2)
                    .arg(b.velocity.z, 0, 'f', 2);
    }
    if (s.scenario == pulse::Scenario::Runner)
        text += QString("\nCourse %1%").arg(s.progress() * 100, 0, 'f', 0);
    if (!m_view->error.isEmpty())
        text += "\n" + m_view->error;
    m_stats->setText(text);
}

bool Window::captureSuite(const QString &directory) {
    QDir dir(directory);
    if (!dir.mkpath("."))
        return false;
    m_view->paused = true;
    if (!m_view->initialized() || !m_view->error.isEmpty())
        return false;
    QJsonArray captures;
    auto capture = [&](const QString &name, pulse::Scenario scenario, float seconds) {
        m_scenario->setCurrentIndex(static_cast<int>(scenario));
        m_view->prepareCapture(scenario, seconds);
        updateStats();
        const auto image = m_view->grabFramebuffer();
        if (image.isNull() || !image.save(dir.filePath(name + ".png")))
            return false;
        QJsonObject entry;
        entry["file"] = name + ".png";
        entry["scenario"] = static_cast<int>(scenario);
        entry["seconds"] = seconds;
        entry["width"] = image.width();
        entry["height"] = image.height();
        entry["active_particles"] =
            static_cast<int>(m_view->simulation.particles.particles().size());
        entry["impacts"] = static_cast<int>(m_view->simulation.impactCount);
        entry["gl_error"] = m_view->error;
        const auto &p = m_view->simulation.parameters;
        entry["seed"] = static_cast<int>(p.seed);
        entry["emission_rate"] = p.emissionRate;
        entry["lifetime"] = p.lifetime;
        entry["capacity"] = static_cast<int>(p.particleLimit);
        entry["restitution"] = p.restitution;
        captures.append(entry);
        return m_view->error.isEmpty();
    };
    using S = pulse::Scenario;
    bool ok = capture("01_runner", S::Runner, .9f);
    ok = capture("02_free_fall", S::FreeFall, .65f) && ok;
    ok = capture("03_force_mass", S::ForceMass, 1.2f) && ok;
    ok = capture("04_bounce", S::Bounce, 1.2f) && ok;
    ok = capture("05_moving_obstacle", S::MovingObstacle, 1.1f) && ok;
    ok = capture("06_gap", S::Gap, 1.3f) && ok;
    ok = capture("07_fast_collision", S::FastCollision, .05f) && ok;
    ok = capture("08_sphere_collision", S::SphereCollision, .7f) && ok;
    ok = capture("09_particles_seed7", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.seed = 19;
    ok = capture("10_particles_seed19", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.seed = 7;
    m_view->simulation.parameters.emissionRate = 0;
    ok = capture("11_zero_emission", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.emissionRate = 3000;
    m_view->simulation.parameters.particleLimit = 128;
    ok = capture("12_capacity128", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters = pulse::Parameters{};
    m_view->simulation.parameters.restitution = 0;
    ok = capture("13_restitution0", S::Bounce, 1.2f) && ok;
    m_view->simulation.parameters.restitution = 1;
    ok = capture("14_restitution1", S::Bounce, 1.2f) && ok;
    m_view->simulation.parameters = pulse::Parameters{};
    m_view->simulation.parameters.lifetime = .2f;
    ok = capture("15_lifetime02", S::ParticleLab, 1.f) && ok;
    m_view->simulation.parameters.lifetime = 2;
    ok = capture("16_lifetime2", S::ParticleLab, 1.f) && ok;
    m_view->simulation.parameters = pulse::Parameters{};
    ok = capture("17_runner_failure", S::Runner, 8.f) && ok;
    m_view->simulation.parameters = pulse::Parameters{};
    m_scenario->setCurrentIndex(0);
    m_view->prepareCapture(S::Runner, .9f);
    updateStats();
    m_view->makeCurrent();
    QJsonObject report;
    report["renderer"] =
        QString::fromLatin1(reinterpret_cast<const char *>(glGetString(GL_RENDERER)));
    report["opengl"] = QString::fromLatin1(reinterpret_cast<const char *>(glGetString(GL_VERSION)));
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 60; ++i) {
        m_view->repaint();
        m_view->makeCurrent();
        glFinish();
    }
    report["paused_runner_render_fps"] = 60000.0 / std::max<qint64>(1, timer.elapsed());
    m_view->doneCurrent();
    m_view->simulation.parameters.emissionRate = 1000;
    m_view->prepareCapture(S::ParticleLab, 1.2f);
    timer.restart();
    for (int i = 0; i < 60; ++i) {
        for (int step = 0; step < 2; ++step)
            m_view->simulation.tick(1.f / 120);
        m_view->repaint();
        m_view->makeCurrent();
        glFinish();
        m_view->doneCurrent();
    }
    report["two_emitters_update_and_render_fps"] = 60000.0 / std::max<qint64>(1, timer.elapsed());
    m_view->simulation.parameters = pulse::Parameters{};
    m_scenario->setCurrentIndex(0);
    m_view->prepareCapture(S::Runner, .9f);
    updateStats();
    ok = grab().save(dir.filePath("00_interface.png")) && ok;
    report["captures"] = captures;
    report["success"] = ok;
    QFile file(dir.filePath("capture_report.json"));
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(report).toJson());
    return ok;
}

bool Window::recordSuite(const QString &directory) {
    if (!m_view->initialized() || !m_view->error.isEmpty())
        return false;
    struct Clip {
        const char *name;
        pulse::Scenario scenario;
        int frames;
    };
    using S = pulse::Scenario;
    const Clip clips[] = {{"runner", S::Runner, 70},
                          {"bounce", S::Bounce, 48},
                          {"moving_obstacle", S::MovingObstacle, 40},
                          {"gap", S::Gap, 38},
                          {"particles", S::ParticleLab, 60}};
    for (const auto &clip : clips) {
        QDir dir(QDir(directory).filePath(QString::fromLatin1(clip.name)));
        if (!dir.mkpath("."))
            return false;
        m_scenario->setCurrentIndex(static_cast<int>(clip.scenario));
        m_view->simulation.parameters = pulse::Parameters{};
        m_view->prepareCapture(clip.scenario, 0);
        for (int frame = 0; frame < clip.frames; ++frame) {
            for (int step = 0; step < 6; ++step) {
                auto &s = m_view->simulation;
                if (clip.scenario == S::Runner) {
                    const auto &b = s.world.bodies[0];
                    s.steering = glm::clamp((2 - b.position.x) * 3 - b.velocity.x, -1.f, 1.f);
                }
                if (clip.scenario == S::ParticleLab && frame == 15 && step == 0)
                    m_view->simulation.triggerBurst();
                m_view->simulation.tick(1.f / 120);
            }
            m_view->repaint();
            const auto image = m_view->grabFramebuffer().scaled(720, 620, Qt::KeepAspectRatio,
                                                                Qt::SmoothTransformation);
            if (!image.save(dir.filePath(QString("frame_%1.png").arg(frame, 3, 10, QChar('0')))))
                return false;
            if (!m_view->error.isEmpty())
                return false;
        }
    }
    return true;
}
