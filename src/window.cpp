#include "window.h"
#include "course.h"
#include "course_editor.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>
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
