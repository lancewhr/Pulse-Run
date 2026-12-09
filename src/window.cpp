#include "window.h"
#include "course.h"
#include "course_editor.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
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
    panel->setFixedWidth(304);
    auto *controls = new QVBoxLayout(panel);
    controls->setContentsMargins(12, 12, 12, 12);
    controls->setSpacing(10);
    auto *title = new QLabel("PULSE RUN");
    QFont titleFont = title->font();
    titleFont.setPointSize(14);
    titleFont.setBold(true);
    title->setFont(titleFont);
    controls->addWidget(title);
    controls->addWidget(new QLabel("PING PHONG / PROJECT 7\nHeran Wang + Qianmo Qin"));
    m_scenario = new QComboBox;
    for (const auto scenario : {pulse::Scenario::Runner, pulse::Scenario::SpikeImpact,
                               pulse::Scenario::Gap, pulse::Scenario::TrailLab})
        m_scenario->addItem(QString::fromUtf8(pulse::Simulation::name(scenario)), static_cast<int>(scenario));
    controls->addWidget(m_scenario);
    m_description = new QLabel;
    m_description->setWordWrap(true);
    m_description->setMinimumHeight(66);
    controls->addWidget(m_description);
    auto *buttons = new QHBoxLayout;
    m_play = new QPushButton("Start");
    auto *reset = new QPushButton("Reset");
    buttons->addWidget(m_play);
    buttons->addWidget(reset);
    controls->addLayout(buttons);
    connect(m_play, &QPushButton::clicked, this, [this] {
        m_view->togglePause();
        m_view->setFocus();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        m_view->reset(m_view->simulation.scenario);
        m_view->setFocus();
    });
    auto *editCourse = new QPushButton("Edit Level…");
    controls->addWidget(editCourse);
    connect(editCourse, &QPushButton::clicked, this, [this] {
        if (!m_editor) {
            m_editor = new CourseEditor(this, [this](const pulse::Course &course) {
                if (m_scenario->currentIndex() != 0) m_scenario->setCurrentIndex(0);
                m_view->playtestCourse(course);
                activateWindow();
                m_view->setFocus();
            });
        }
        if (!m_view->paused && (m_view->previewing() || m_view->simulation.state == pulse::RunState::Playing))
            m_view->togglePause();
        m_editor->show();
        m_editor->raise();
        m_editor->activateWindow();
    });
    auto *form = new QFormLayout;
    form->setVerticalSpacing(9);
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
    auto *audioEnabled = new QCheckBox("Game audio");
    audioEnabled->setChecked(true);
    controls->addWidget(audioEnabled);
    connect(audioEnabled, &QCheckBox::toggled, this, [this](bool enabled) { m_view->audio.setMuted(!enabled); });
    auto *visualSpeedRow = new QWidget;
    auto *visualSpeedLayout = new QHBoxLayout(visualSpeedRow);
    visualSpeedLayout->setContentsMargins(0, 0, 0, 0);
    auto *visualSpeed = new QSlider(Qt::Horizontal);
    visualSpeed->setObjectName("visualSpeedSlider");
    visualSpeed->setAccessibleName("Visual Speed");
    visualSpeed->setRange(10, 20);
    visualSpeed->setPageStep(2);
    visualSpeed->setValue(qRound(m_view->visualSpeed * 10));
    visualSpeed->setToolTip("1.0× to 2.0×. Changes the view down the track while keeping the gameplay and music timing.");
    auto *visualSpeedValue = new QLabel(QString("%1×").arg(m_view->visualSpeed, 0, 'f', 1));
    visualSpeedLayout->addWidget(visualSpeed, 1);
    visualSpeedLayout->addWidget(visualSpeedValue);
    form->addRow("Visual Speed", visualSpeedRow);
    connect(visualSpeed, &QSlider::valueChanged, this, [this, visualSpeedValue](int value) {
        m_view->visualSpeed = value / 10.f;
        visualSpeedValue->setText(QString("%1×").arg(m_view->visualSpeed, 0, 'f', 1));
        m_view->update();
    });
    auto *hdr = new QCheckBox("HDR tone mapping");
    hdr->setChecked(true);
    controls->addWidget(hdr);
    connect(hdr, &QCheckBox::toggled, this, [this](bool enabled) { m_view->toneMapping = enabled; m_view->update(); });
    addDouble("Exposure", m_view->exposure, 0, 5, .1, [this](float v) { m_view->exposure = v; m_view->update(); });
    auto *preview = addDouble("Preview seconds", m_view->previewDuration, 2, 20, .5,
                              [this](float seconds) { m_view->previewDuration = seconds; });
    preview->setToolTip("Track flyover duration. The transition to the follow camera adds 1.5 seconds. Reset to replay.");
    auto *rate = addDouble("Particle emission / s", m_view->simulation.parameters.emissionRate, 0, 3000, 30,
                          [this](float v) { m_view->simulation.parameters.emissionRate = v; });
    controls->addLayout(form);
    auto *trail = new QCheckBox("Particle trail");
    trail->setChecked(true);
    controls->addWidget(trail);
    connect(trail, &QCheckBox::toggled, this, [this](bool enabled) {
        m_view->simulation.parameters.trailEnabled = enabled;
        m_view->setFocus();
    });
    auto *note = new QLabel("SPACE: start / pause\nA / D or arrows: steer\nR: reset     F1: show / hide controls");
    note->setWordWrap(true);
    controls->addWidget(note);
    m_stats = new QLabel;
    m_stats->setWordWrap(true);
    m_stats->setFrameStyle(QFrame::StyledPanel);
    m_stats->setMargin(8);
    controls->addWidget(m_stats);
    auto *hide = new QPushButton("Hide controls (F1)");
    controls->addWidget(hide);
    controls->addStretch();
    auto *scroll = new QScrollArea;
    scroll->setWidget(panel);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(322);
    layout->insertWidget(0, scroll);
    setCentralWidget(root);
    auto toggleControls = [this, scroll] {
        scroll->setVisible(!scroll->isVisible());
        m_view->setFocus();
    };
    connect(hide, &QPushButton::clicked, this, toggleControls);
    connect(new QShortcut(QKeySequence(Qt::Key_F1), this), &QShortcut::activated, this, toggleControls);
    auto selectScenario = [this, form, rate, trail, audioEnabled, visualSpeedRow, preview](int index) {
        if (index < 0) return;
        const auto scenario = static_cast<pulse::Scenario>(m_scenario->itemData(index).toInt());
        const bool game = scenario == pulse::Scenario::Runner;
        const bool particles = game || scenario == pulse::Scenario::TrailLab;
        form->setRowVisible(preview, game);
        audioEnabled->setVisible(game);
        form->setRowVisible(visualSpeedRow, game);
        form->setRowVisible(rate, particles);
        trail->setVisible(particles);
        m_view->reset(scenario);
        m_view->setFocus();
        updateStats();
    };
    connect(m_scenario, qOverload<int>(&QComboBox::currentIndexChanged), this, selectScenario);
    connect(m_view, &Viewport::statsChanged, this, [this] { updateStats(); });
    selectScenario(0);
}

void Window::closeEvent(QCloseEvent *event) {
    if (m_editor && !m_editor->confirmDiscard()) event->ignore();
    else QMainWindow::closeEvent(event);
}

void Window::updateStats() {
    const auto &s = m_view->simulation;
    m_description->setText(QString::fromUtf8(pulse::Simulation::description(s.scenario)));
    const bool ready = s.state == pulse::RunState::Ready;
    const bool ended = s.state == pulse::RunState::Failed || s.state == pulse::RunState::Complete;
    m_play->setText(ended ? "Replay" : ready && !m_view->previewing() ? "Start" : m_view->paused ? "Resume" : "Pause");
    QString status = m_view->previewing() ? "Course preview" : ready ? "Ready" :
                     s.state == pulse::RunState::Failed ? "Run ended" :
                     s.state == pulse::RunState::Complete ? "Complete" : m_view->paused ? "Paused" : "Playing";
    QString text = QString("%1 FPS  |  %2").arg(m_view->fps, 0, 'f', 0).arg(status);
    if (s.scenario == pulse::Scenario::Runner)
        text += QString("\nCourse %1%").arg(s.progress() * 100, 0, 'f', 0);
    if (s.scenario == pulse::Scenario::TrailLab)
        text += QString("\nActive particles: %1").arg(s.particles.particles().size());
    if (!s.shatter.shards().empty()) {
        const auto resting = std::count_if(s.shatter.shards().begin(), s.shatter.shards().end(),
                                           [](const auto &shard) { return shard.sleeping; });
        text += QString("\nShards %1  |  Resting %2").arg(s.shatter.shards().size()).arg(resting);
    }
    if (!m_view->error.isEmpty()) text += "\n" + m_view->error;
    if (!m_view->audio.error().isEmpty()) text += "\n" + m_view->audio.error();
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
    QJsonObject checks;
    bool ok = true;
    auto check = [&](const QString &name, bool passed) { checks[name] = passed; ok = passed && ok; };
    check("four_presentation_scenes", m_scenario->count() == 4);
    for (int i = 0; i < m_scenario->count(); ++i) {
        m_scenario->setCurrentIndex(i);
        check(QString("showcase_selection_%1").arg(i),
              static_cast<int>(m_view->simulation.scenario) == m_scenario->itemData(i).toInt());
    }
    m_scenario->setCurrentIndex(0);
    auto capture = [&](const QString &name, pulse::Scenario scenario, float seconds) {
        m_scenario->setCurrentIndex(m_scenario->findData(static_cast<int>(scenario)));
        m_view->prepareCapture(scenario, seconds);
        updateStats();
        const auto &s = m_view->simulation;
        const auto time = s.visualTime;
        const auto population = s.particles.particles().size();
        const auto shardCount = s.shatter.shards().size();
        const float particleAge = population ? s.particles.particles().front().age : 0;
        const glm::vec3 shardPosition = shardCount ? s.shatter.shards().front().position : glm::vec3(0);
        m_view->advanceFrame(.2);
        check(name + "_paused", s.visualTime == time && s.particles.particles().size() == population &&
              s.shatter.shards().size() == shardCount &&
              (!population || s.particles.particles().front().age == particleAge) &&
              (!shardCount || s.shatter.shards().front().position == shardPosition));
        using S = pulse::Scenario;
        if (scenario == S::SpikeImpact || scenario == S::MovingSpike)
            check(name + "_shatters_once", s.state == pulse::RunState::Failed && s.shatter.shattered() && s.impactCount == 1);
        if (scenario == S::Gap && seconds > 2)
            check(name + "_falls_without_shattering", s.state == pulse::RunState::Failed && !s.shatter.shattered());
        if (scenario == S::ShardLanding && seconds > 5)
            check(name + "_resting_debris", std::any_of(s.shatter.shards().begin(), s.shatter.shards().end(),
                                                        [](const auto &shard) { return shard.sleeping; }));
        if (scenario == S::ParticleBurst)
            check(name + "_population", seconds > 1 ? population == 0 : population > 0);
        if (scenario == S::TrailLab && s.state == pulse::RunState::Playing)
            check(name + "_fixed_speed_and_trail", std::abs(s.world.bodies[0].velocity.z + pulse::runnerSpeed) < .001f && population > 0);
        if (scenario == S::ParticleLab && s.parameters.emissionRate == 0)
            check(name + "_zero_emission", population == 0);
        if (scenario == S::ParticleLab && s.parameters.particleLimit == 128)
            check(name + "_capacity", population <= 128 && s.particles.dropped() > 0);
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
        entry["shards"] = static_cast<int>(m_view->simulation.shatter.shards().size());
        entry["shattered"] = m_view->simulation.shatter.shattered();
        entry["state"] = static_cast<int>(m_view->simulation.state);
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
    ok = capture("01_runner", S::Runner, .9f) && ok;
    ok = capture("02_free_fall", S::FreeFall, .65f) && ok;
    ok = capture("03_force_mass", S::ForceMass, 1.2f) && ok;
    ok = capture("04_fixed_speed_gap", S::Gap, 1.8f) && ok;
    ok = capture("04_gap_failure", S::Gap, 2.5f) && ok;
    ok = capture("05_fixed_spike_shatter", S::SpikeImpact, 1.2f) && ok;
    ok = capture("06_moving_spike_shatter", S::MovingSpike, 1.2f) && ok;
    ok = capture("07_debris_flying", S::ShardLanding, .35f) && ok;
    ok = capture("07_debris_settled", S::ShardLanding, 6.f) && ok;
    ok = capture("08_game_trail", S::TrailLab, .9f) && ok;
    ok = capture("08_game_trail_near_end", S::TrailLab, 3.15f) && ok;
    ok = capture("08_game_trail_complete", S::TrailLab, 5.f) && ok;
    ok = capture("09_impact_burst", S::ParticleBurst, .15f) && ok;
    ok = capture("09_burst_expired", S::ParticleBurst, 2.f) && ok;
    ok = capture("10_particles_seed7", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.seed = 19;
    ok = capture("10_particles_seed19", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.seed = 7;
    m_view->simulation.parameters.emissionRate = 0;
    ok = capture("11_zero_emission", S::ParticleLab, .7f) && ok;
    m_view->simulation.parameters.emissionRate = 3000;
    m_view->simulation.parameters.particleLimit = 128;
    ok = capture("12_capacity128", S::ParticleLab, .7f) && ok;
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
        if (m_view->grabFramebuffer().isNull()) ok = false;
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
        if (m_view->grabFramebuffer().isNull()) ok = false;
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
    report["checks"] = checks;
    report["scenario_count"] = static_cast<int>(pulse::Scenario::Count);
    report["showcase_count"] = m_scenario->count();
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
                          {"fixed_spike", S::SpikeImpact, 70},
                          {"moving_spike", S::MovingSpike, 70},
                          {"debris", S::ShardLanding, 100},
                          {"gap", S::Gap, 50},
                          {"trail", S::TrailLab, 50},
                          {"impact_particles", S::ParticleBurst, 40},
                          {"particles", S::ParticleLab, 60}};
    for (const auto &clip : clips) {
        QDir dir(QDir(directory).filePath(QString::fromLatin1(clip.name)));
        if (!dir.mkpath("."))
            return false;
        m_scenario->setCurrentIndex(m_scenario->findData(static_cast<int>(clip.scenario)));
        m_view->simulation.parameters = pulse::Parameters{};
        m_view->prepareCapture(clip.scenario, 0);
        for (int frame = 0; frame < clip.frames; ++frame) {
            for (int step = 0; step < 6; ++step) {
                auto &s = m_view->simulation;
                if (clip.scenario == S::Runner) {
                    const auto &b = s.world.bodies[0];
                    s.steering = glm::clamp((2 - b.position.x) * 3 - b.velocity.x, -1.f, 1.f);
                }
                if (((clip.scenario == S::ParticleLab && frame == 15) ||
                     (clip.scenario == S::TrailLab && (frame == 15 || frame == 30))) && step == 0)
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
