#include "course_editor.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineF>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>

namespace {

constexpr int rowHeight = 38;
constexpr int leftMargin = 62;
constexpr int rightMargin = 14;
constexpr double previewStepsPerBeat = 96;
constexpr std::array laneNames{"Left", "Middle", "Right"};
constexpr std::array cellLabels{"Empty", "Gap", "Fixed", "Moving", "Glass"};
constexpr std::array toolNames{"Select", "Gap", "Fixed", "Moving", "Glass", "Erase"};

} // namespace

class CourseGrid : public QWidget {
  public:
    CourseGrid(const pulse::Course &course, std::function<void(int, int)> select,
               std::function<void(int, int)> extend, std::function<void(int, int, bool)> apply,
               std::function<void(bool, double)> move, std::function<bool()> selecting,
               std::function<void()> eraseSelection)
        : m_course(course), m_select(std::move(select)), m_extend(std::move(extend)),
          m_apply(std::move(apply)), m_move(std::move(move)), m_selecting(std::move(selecting)),
          m_eraseSelection(std::move(eraseSelection)) {
        setMinimumWidth(340);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName("Three-lane course grid");
    }

    int rowY(int row) const { return (m_course.finishRow() - row) * rowHeight; }

    void showSelection(int row, int lane, const QRect &cells) {
        m_selectedRow = row;
        m_selectedLane = lane;
        m_cells = cells;
        setFixedHeight((m_course.finishRow() + 1) * rowHeight);
        update();
    }
    void showSeconds(double seconds) { m_seconds = seconds; update(); }

  protected:
    void paintEvent(QPaintEvent *event) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(event->rect(), QColor("#141a26"));
        const int first = std::max(0, event->rect().top() / rowHeight);
        const int last = std::min(m_course.finishRow(), event->rect().bottom() / rowHeight);
        for (int index = first; index <= last; ++index)
            paintRow(painter, m_course.finishRow() - index, index * rowHeight);
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) return;
        const int index = static_cast<int>(event->position().y()) / rowHeight;
        const int row = std::clamp(m_course.finishRow() - index, 0, m_course.finishRow());
        if (event->button() == Qt::LeftButton && singleCell() && row == m_selectedRow && m_course.editable(row)) {
            const auto &selected = m_course.cell(row, m_selectedLane);
            if (selected.kind == pulse::CellKind::Moving) {
                const auto handles = endpoints(selected.motion, rowY(row));
                if (QLineF(event->position(), handles[0]).length() <= 10) m_drag = 1;
                else if (QLineF(event->position(), handles[1]).length() <= 10) m_drag = 2;
                if (m_drag) return;
            }
        }
        const double x = event->position().x();
        if (x < leftMargin || x >= width() - rightMargin || !m_course.editable(row)) return;
        const int lane = static_cast<int>((x - leftMargin) / laneWidth()) - 1;
        if (event->button() == Qt::LeftButton && m_selecting()) {
            m_boxSelecting = true;
            m_select(row, lane);
            return;
        }
        m_apply(row, lane, event->button() == Qt::RightButton);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        if (!(event->buttons() & Qt::LeftButton)) return;
        if (m_drag) {
            const double lane = (event->position().x() - laneX(0)) / laneWidth();
            m_move(m_drag == 1, std::clamp(std::round(lane * 100) / 100, -1.0, 1.0));
        } else if (m_boxSelecting) {
            const int column = std::floor((event->position().x() - leftMargin) / laneWidth());
            const int row = m_course.finishRow() - static_cast<int>(event->position().y()) / rowHeight;
            m_extend(std::clamp(row, 1, m_course.finishRow() - 1), std::clamp(column - 1, -1, 1));
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            m_drag = 0;
            m_boxSelecting = false;
        }
    }

    void keyPressEvent(QKeyEvent *event) override {
        int row = m_selectedRow, lane = m_selectedLane;
        switch (event->key()) {
        case Qt::Key_Up: ++row; break;
        case Qt::Key_Down: --row; break;
        case Qt::Key_Left: --lane; break;
        case Qt::Key_Right: ++lane; break;
        case Qt::Key_Space: m_apply(row, lane, false); return;
        case Qt::Key_Delete:
        case Qt::Key_Backspace: m_eraseSelection(); return;
        default: QWidget::keyPressEvent(event); return;
        }
        m_select(std::clamp(row, 1, m_course.finishRow() - 1), std::clamp(lane, -1, 1));
    }

  private:
    bool singleCell() const { return m_cells.width() == 1 && m_cells.height() == 1; }
    double laneWidth() const { return (width() - leftMargin - rightMargin) / 3.0; }
    double laneX(double lane) const { return leftMargin + (lane + 1.5) * laneWidth(); }
    std::array<QPointF, 2> endpoints(const pulse::Sweep &move, int y) const {
        return {QPointF(laneX(move.startLane), y + 9), QPointF(laneX(move.endLane), y + 29)};
    }

    void paintRow(QPainter &painter, int row, int y) {
        const bool editable = m_course.editable(row);
        painter.setPen(QColor("#d0d8e8"));
        painter.drawText(QRect(3, y, leftMargin - 10, rowHeight), Qt::AlignRight | Qt::AlignVCenter,
                         row == 0 ? QString("Start") :
                         row == m_course.finishRow() ? QString("Finish") : QString::number(row));
        for (int lane = -1; lane <= 1; ++lane) {
            const QRectF rect(laneX(lane) - laneWidth() / 2 + 2, y + 2, laneWidth() - 4, rowHeight - 4);
            const auto kind = editable ? m_course.cell(row, lane).kind : pulse::CellKind::Empty;
            const bool selected = m_cells.contains(lane, row);
            QColor fill = editable ? QColor("#263146") : QColor("#243343");
            if (kind == pulse::CellKind::Gap) fill = QColor("#151522");
            if (kind == pulse::CellKind::Fixed) fill = QColor("#194654");
            if (kind == pulse::CellKind::Moving) fill = QColor("#46304b");
            if (kind == pulse::CellKind::Glass) fill = QColor("#38536e");
            painter.setPen(QPen(selected ? QColor("#ffc1e7") : QColor("#354157"), selected ? 2 : 1));
            painter.setBrush(selected && !singleCell() ? fill.lighter(155) : fill);
            painter.drawRoundedRect(rect, 4, 4);
            if (kind != pulse::CellKind::Empty) {
                painter.setPen(kind == pulse::CellKind::Fixed ? QColor("#86f2f4") : QColor("#ead3eb"));
                const auto labelRect = kind == pulse::CellKind::Moving ? rect.adjusted(6, 1, -6, 0) : rect;
                painter.drawText(labelRect, kind == pulse::CellKind::Moving ? Qt::AlignLeft | Qt::AlignTop
                                                                           : Qt::AlignCenter,
                                 QLatin1String(cellLabels[static_cast<int>(kind)]));
            }
        }
        if (!editable) return;
        for (int lane = -1; lane <= 1; ++lane) {
            const auto &cell = m_course.cell(row, lane);
            if (cell.kind == pulse::CellKind::Moving && (!singleCell() || row != m_selectedRow || lane != m_selectedLane))
                paintSweep(painter, cell.motion, y, false);
        }
        if (singleCell() && row == m_selectedRow && m_course.cell(row, m_selectedLane).kind == pulse::CellKind::Moving)
            paintSweep(painter, m_course.cell(row, m_selectedLane).motion, y, true);
    }

    void paintSweep(QPainter &painter, const pulse::Sweep &move, int y, bool selected) {
        const auto handles = endpoints(move, y);
        const double center = laneX(m_course.sweepMotion(move).position(m_seconds) / 2);
        painter.setPen(QPen(selected ? QColor("#f6a7d5") : QColor("#af79ac"), 2));
        painter.drawLine(QPointF(handles[0].x(), y + 19), QPointF(handles[1].x(), y + 19));
        painter.setPen(Qt::NoPen);
        painter.setBrush(selected ? QColor("#f76aab") : QColor("#ba5f93"));
        const double halfWidth = laneWidth() * pulse::obstacleHalfWidth / 2;
        painter.drawRoundedRect(QRectF(center - halfWidth, y + 15, 2 * halfWidth, 8), 3, 3);
        if (!selected) return;
        for (int i = 0; i < 2; ++i) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#ffe4f3"));
            painter.drawEllipse(handles[i], 8, 8);
            painter.setPen(QColor("#422239"));
            painter.drawText(QRectF(handles[i].x() - 8, handles[i].y() - 8, 16, 16),
                             Qt::AlignCenter, i == 0 ? "A" : "B");
        }
    }

    const pulse::Course &m_course;
    std::function<void(int, int)> m_select;
    std::function<void(int, int)> m_extend;
    std::function<void(int, int, bool)> m_apply;
    std::function<void(bool, double)> m_move;
    std::function<bool()> m_selecting;
    std::function<void()> m_eraseSelection;
    QRect m_cells;
    int m_selectedRow = 0, m_selectedLane = 0;
    int m_drag = 0;
    bool m_boxSelecting = false;
    double m_seconds = 0;
};

CourseEditor::CourseEditor(QWidget *parent, std::function<void(const pulse::Course &)> playtest)
    : QDialog(parent) {
    setWindowTitle("Pulse Run – Course Editor");
    resize(960, 740);
    auto *layout = new QVBoxLayout(this);
    auto *toolbar = new QHBoxLayout;
    auto *open = new QPushButton("Open JSON…");
    m_save = new QPushButton("Save");
    auto *saveAs = new QPushButton("Save As…");
    m_document = new QLabel;
    m_document->setTextFormat(Qt::PlainText);
    toolbar->addWidget(open);
    toolbar->addWidget(m_save);
    toolbar->addWidget(saveAs);
    toolbar->addWidget(m_document, 1);
    layout->addLayout(toolbar);
    connect(open, &QPushButton::clicked, this, &CourseEditor::openCourse);
    connect(m_save, &QPushButton::clicked, this, [this] { save(false); });
    connect(saveAs, &QPushButton::clicked, this, [this] { save(true); });
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, [this] { save(false); });

    auto *body = new QHBoxLayout;
    auto *track = new QVBoxLayout;
    auto *palette = new QHBoxLayout;
    auto *tools = new QButtonGroup(this);
    for (int i = 0; i < static_cast<int>(toolNames.size()); ++i) {
        auto *tool = new QPushButton(toolNames[i]);
        tool->setCheckable(true);
        tools->addButton(tool, i);
        tool->setChecked(i == 0);
        palette->addWidget(tool);
    }
    connect(tools, &QButtonGroup::idClicked, this, [this](int id) { m_tool = static_cast<Tool>(id); });
    palette->addStretch();
    m_addRow = new QPushButton("Add Row");
    m_addRow->setToolTip("Insert a new empty row just before the finish.");
    palette->addWidget(m_addRow);
    connect(m_addRow, &QPushButton::clicked, this, &CourseEditor::addRow);
    track->addLayout(palette);
    auto *lanes = new QHBoxLayout;
    lanes->setContentsMargins(leftMargin, 0, rightMargin + 16, 0);
    for (const char *name : laneNames) {
        auto *label = new QLabel(name);
        label->setAlignment(Qt::AlignCenter);
        lanes->addWidget(label, 1);
    }
    track->addLayout(lanes);
    m_grid = new CourseGrid(m_course, [this](int row, int lane) { selectCell(row, lane); },
                           [this](int row, int lane) { extendSelection(row, lane); },
                           [this](int row, int lane, bool erase) { applyTool(row, lane, erase); },
                           [this](bool start, double lane) {
        auto &move = m_course.cell(m_row, m_lane).motion;
        auto &endpoint = start ? move.startLane : move.endLane;
        if (endpoint == lane) return;
        endpoint = lane;
        changed();
    }, [this] { return m_tool == Tool::Select; }, [this] { eraseSelection(); });
    m_scroll = new QScrollArea;
    m_scroll->setWidget(m_grid);
    m_scroll->setWidgetResizable(true);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    track->addWidget(m_scroll, 1);
    body->addLayout(track, 1);

    auto *inspector = new QWidget;
    inspector->setFixedWidth(280);
    auto *details = new QVBoxLayout(inspector);
    details->setContentsMargins(6, 0, 2, 0);
    auto *timing = new QFormLayout;
    auto makeNumber = [](double low, double high, double step, int decimals) {
        auto *input = new QDoubleSpinBox;
        input->setDecimals(decimals);
        input->setRange(low, high);
        input->setSingleStep(step);
        input->setKeyboardTracking(false);
        return input;
    };
    m_bpm = makeNumber(20, 400, 1, 2);
    m_offset = makeNumber(-30, 30, .01, 3);
    m_offset->setSuffix(" s");
    m_offset->setToolTip("Time of beat zero, measured from the start of the run.");
    timing->addRow("BPM", m_bpm);
    timing->addRow("First beat offset", m_offset);
    m_beatSyncedRunner = new QCheckBox("5 rows per 4 beats");
    timing->addRow("Runner speed", m_beatSyncedRunner);
    details->addLayout(timing);

    m_selection = new QLabel;
    m_selection->setStyleSheet("font-weight: bold; margin-top: 12px;");
    details->addWidget(m_selection);
    m_arrival = new QLabel;
    details->addWidget(m_arrival);
    m_properties = new QFormLayout;
    m_startLane = makeNumber(-1, 1, .05, 2);
    m_endLane = makeNumber(-1, 1, .05, 2);
    m_startLane->setToolTip("Lane position: -1 left, 0 middle, 1 right.");
    m_endLane->setToolTip(m_startLane->toolTip());
    m_startBeat = makeNumber(-1024, 1024, .25, 4);
    m_period = makeNumber(.25, 64, .25, 4);
    m_properties->addRow("A · Start position", m_startLane);
    m_properties->addRow("B · End position", m_endLane);
    m_properties->addRow("Beat at A", m_startBeat);
    m_properties->addRow("Round trip (beats)", m_period);
    details->addLayout(m_properties);
    m_eraseCell = new QPushButton("Erase Cell");
    connect(m_eraseCell, &QPushButton::clicked, this, &CourseEditor::eraseSelection);
    details->addWidget(m_eraseCell);
    m_deleteRows = new QPushButton("Delete Row");
    m_deleteRows->setToolTip("Remove every lane in the selected rows and close the gap in the track.");
    connect(m_deleteRows, &QPushButton::clicked, this, &CourseEditor::deleteRows);
    details->addWidget(m_deleteRows);
    auto *hint = new QLabel("Drag with Select to select multiple cells. Right-click to erase one cell. Select a moving block to drag A and B.");
    hint->setWordWrap(true);
    details->addWidget(hint);
    m_status = new QLabel;
    m_status->setWordWrap(true);
    details->addWidget(m_status);
    details->addStretch();
    body->addWidget(inspector);
    layout->addLayout(body, 1);

    auto *footer = new QHBoxLayout;
    m_timeline = new QLabel;
    m_timeline->setMinimumWidth(168);
    m_scrub = new QSlider(Qt::Horizontal);
    m_scrub->setAccessibleName("Beat preview");
    m_scrub->setSingleStep(static_cast<int>(previewStepsPerBeat / 4));
    m_scrub->setPageStep(static_cast<int>(previewStepsPerBeat));
    m_playtest = new QPushButton("Playtest");
    footer->addWidget(m_timeline);
    footer->addWidget(m_scrub, 1);
    footer->addWidget(m_playtest);
    layout->addLayout(footer);
    connect(m_scrub, &QSlider::valueChanged, this, &CourseEditor::previewBeat);
    connect(m_bpm, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        if (!m_refreshing) { m_course.bpm = value; changed(); }
    });
    connect(m_beatSyncedRunner, &QCheckBox::toggled, this, [this](bool enabled) {
        if (!m_refreshing) { m_course.beatSyncedRunner = enabled; changed(); }
    });
    connect(m_offset, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        if (!m_refreshing) { m_course.firstBeatOffsetSeconds = value; changed(); }
    });
    auto connectMotion = [this](QDoubleSpinBox *control, double pulse::Sweep::*field) {
        connect(control, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, field](double value) {
            if (m_refreshing) return;
            m_course.cell(m_row, m_lane).motion.*field = value;
            changed();
        });
    };
    connectMotion(m_startLane, &pulse::Sweep::startLane);
    connectMotion(m_endLane, &pulse::Sweep::endLane);
    connectMotion(m_startBeat, &pulse::Sweep::startBeat);
    connectMotion(m_period, &pulse::Sweep::periodBeats);
    connect(m_playtest, &QPushButton::clicked, this, [this, playtest = std::move(playtest)] {
        if (!pulse::validateCourse(m_course).isEmpty()) return;
        hide();
        playtest(m_course);
    });
    for (auto *button : findChildren<QPushButton *>()) button->setAutoDefault(false);
    refresh();
}

void CourseEditor::refresh() {
    m_refreshing = true;
    const auto &cell = m_course.cell(m_row, m_lane);
    m_document->setText((m_path.isEmpty() ? QString("Default course") : QFileInfo(m_path).fileName()) +
                        (m_dirty ? " *" : ""));
    m_document->setToolTip(m_path);
    const int selectionSize = m_selectedCells.width() * m_selectedCells.height();
    m_selection->setText(selectionSize == 1
        ? QString("Row %1 · %2 · %3").arg(m_row)
            .arg(QLatin1String(laneNames[m_lane + 1]), QLatin1String(cellLabels[static_cast<int>(cell.kind)]))
        : QString("%1 cells selected").arg(selectionSize));
    m_bpm->setValue(m_course.bpm);
    m_offset->setValue(m_course.firstBeatOffsetSeconds);
    m_beatSyncedRunner->setChecked(m_course.beatSyncedRunner);
    m_arrival->setVisible(selectionSize == 1);
    m_arrival->setText(QString("Arrive at beat %1").arg(m_course.arrivalBeat(m_row), 0, 'f', 2));
    const bool moving = selectionSize == 1 && cell.kind == pulse::CellKind::Moving;
    m_eraseCell->setText(selectionSize == 1 ? "Erase Cell" : "Erase Selected Cells");
    m_eraseCell->setEnabled(selectionSize > 1 || cell.kind != pulse::CellKind::Empty);
    m_addRow->setEnabled(m_course.finishRow() < pulse::maxFinishRow);
    m_deleteRows->setText(m_selectedCells.height() == 1 ? "Delete Row" : "Delete Rows");
    m_deleteRows->setEnabled(m_course.finishRow() - m_selectedCells.height() >= 2);
    for (auto *control : {m_startLane, m_endLane, m_startBeat, m_period})
        m_properties->setRowVisible(control, moving);
    if (moving) {
        m_startLane->setValue(cell.motion.startLane);
        m_endLane->setValue(cell.motion.endLane);
        m_startBeat->setValue(cell.motion.startBeat);
        m_period->setValue(cell.motion.periodBeats);
    }
    const QString error = pulse::validateCourse(m_course);
    m_status->setText(error);
    m_save->setEnabled(error.isEmpty());
    m_playtest->setEnabled(error.isEmpty());
    m_grid->showSelection(m_row, m_lane, m_selectedCells);
    m_scrub->setRange(std::floor(m_course.beatAt(0) * previewStepsPerBeat),
                      std::ceil(m_course.beatAt((2 - m_course.finishZ()) / m_course.forwardSpeed()) * previewStepsPerBeat));
    previewBeat();
    m_refreshing = false;
}

void CourseEditor::previewBeat() {
    const double beat = m_scrub->value() / previewStepsPerBeat;
    const double duration = (2 - m_course.finishZ()) / m_course.forwardSpeed();
    const double seconds = std::clamp((beat - m_course.beatAt(0)) * 60 / m_course.bpm, 0.0, duration);
    m_timeline->setText(QString("Beat %1   ·   %2 s").arg(m_course.beatAt(seconds), 0, 'f', 2).arg(seconds, 0, 'f', 2));
    m_grid->showSeconds(seconds);
}

void CourseEditor::changed() {
    m_dirty = true;
    refresh();
}

void CourseEditor::selectCell(int row, int lane) {
    m_row = row;
    m_lane = lane;
    m_selectedCells = {lane, row, 1, 1};
    refresh();
    m_scroll->ensureVisible(0, m_grid->rowY(row) + rowHeight / 2, 0, rowHeight / 2);
}

void CourseEditor::extendSelection(int row, int lane) {
    const QRect cells(std::min(m_lane, lane), std::min(m_row, row),
                      std::abs(m_lane - lane) + 1, std::abs(m_row - row) + 1);
    if (m_selectedCells != cells) {
        m_selectedCells = cells;
        refresh();
    }
    m_scroll->ensureVisible(0, m_grid->rowY(row) + rowHeight / 2, 0, rowHeight / 2);
}

void CourseEditor::eraseSelection() {
    bool erased = false;
    for (int row = m_selectedCells.top(); row <= m_selectedCells.bottom(); ++row) {
        for (int lane = m_selectedCells.left(); lane <= m_selectedCells.right(); ++lane) {
            auto &cell = m_course.cell(row, lane);
            if (cell.kind == pulse::CellKind::Empty) continue;
            cell = {};
            erased = true;
        }
    }
    if (erased) changed();
}

void CourseEditor::applyTool(int row, int lane, bool erase) {
    if (!m_course.editable(row)) return;
    auto &cell = m_course.cell(row, lane);
    if (erase || m_tool == Tool::Erase) {
        if (cell.kind != pulse::CellKind::Empty) {
            cell = {};
            m_dirty = true;
        }
    } else if (cell.kind == pulse::CellKind::Empty && m_tool != Tool::Select) {
        switch (m_tool) {
        case Tool::Gap: cell.kind = pulse::CellKind::Gap; break;
        case Tool::Fixed: cell.kind = pulse::CellKind::Fixed; break;
        case Tool::Glass: cell.kind = pulse::CellKind::Glass; break;
        case Tool::Moving:
            cell = {pulse::CellKind::Moving, {static_cast<double>(lane), lane == 1 ? .9 : lane + .1, 0, 4}};
            break;
        default: break;
        }
        m_dirty = true;
    }
    selectCell(row, lane);
}

void CourseEditor::addRow() {
    if (m_course.finishRow() >= pulse::maxFinishRow) return;
    const int row = m_course.finishRow();
    m_course.rows.emplace_back();
    m_dirty = true;
    selectCell(row, m_lane);
    m_scroll->verticalScrollBar()->setValue(0);
}

void CourseEditor::deleteRows() {
    const int first = m_selectedCells.top();
    if (!m_course.removeRows(first, m_selectedCells.bottom())) return;
    m_dirty = true;
    selectCell(std::min(first, m_course.finishRow() - 1), m_lane);
}

bool CourseEditor::confirmDiscard() {
    if (!m_dirty) return true;
    const auto action = QMessageBox::question(this, "Unsaved course", "Save changes to this course?",
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                              QMessageBox::Save);
    if (action == QMessageBox::Save) return save(false);
    return action == QMessageBox::Discard;
}

void CourseEditor::openCourse() {
    const auto path = QFileDialog::getOpenFileName(this, "Open course", m_path, "Course JSON (*.json)");
    if (path.isEmpty() || !confirmDiscard()) return;
    pulse::Course candidate;
    QString error;
    if (!pulse::loadCourse(path, candidate, error)) {
        QMessageBox::warning(this, "Could not open course", error);
        return;
    }
    m_course = std::move(candidate);
    m_path = path;
    m_dirty = false;
    selectCell(m_course.finishRow() - 1, 0);
    m_scroll->verticalScrollBar()->setValue(0);
}

bool CourseEditor::save(bool choosePath) {
    QString error = pulse::validateCourse(m_course);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Could not save course", error);
        return false;
    }
    auto path = m_path;
    if (choosePath || path.isEmpty()) {
        const QFileInfo initial(path.isEmpty() ? QString("course.json") : path);
        QFileDialog dialog(this, "Save course", initial.absolutePath(), "Course JSON (*.json)");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("json");
        dialog.selectFile(initial.fileName());
        if (dialog.exec() != QDialog::Accepted) return false;
        path = dialog.selectedFiles().front();
    }
    if (!pulse::saveCourse(path, m_course, error)) {
        QMessageBox::warning(this, "Could not save course", error);
        return false;
    }
    m_path = path;
    m_dirty = false;
    refresh();
    return true;
}
