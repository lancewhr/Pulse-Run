#pragma once

#include "course.h"
#include <QDialog>
#include <QRect>
#include <functional>

class CourseGrid;
class QCheckBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;

class CourseEditor : public QDialog {
  public:
    CourseEditor(QWidget *parent, std::function<void(const pulse::Course &)> playtest);
    bool confirmDiscard();

  private:
    enum class Tool { Select, Gap, Fixed, Moving, Glass, Erase };

    void refresh();
    void changed();
    void selectCell(int row, int lane);
    void extendSelection(int row, int lane);
    void eraseSelection();
    void applyTool(int row, int lane, bool erase);
    void addRow();
    void deleteRows();
    void previewBeat();
    void openCourse();
    bool save(bool choosePath);

    pulse::Course m_course = pulse::defaultCourse();
    QString m_path = pulse::defaultCourseFile();
    int m_row = m_course.finishRow() - 1, m_lane = 0;
    QRect m_selectedCells{m_lane, m_row, 1, 1};
    Tool m_tool = Tool::Select;
    bool m_dirty = false;
    bool m_refreshing = false;
    CourseGrid *m_grid;
    QScrollArea *m_scroll;
    QSlider *m_scrub;
    QFormLayout *m_properties;
    QCheckBox *m_beatSyncedRunner;
    QLabel *m_document, *m_selection, *m_arrival, *m_timeline, *m_status;
    QDoubleSpinBox *m_bpm, *m_offset, *m_startLane, *m_endLane, *m_startBeat, *m_period;
    QPushButton *m_addRow, *m_deleteRows, *m_eraseCell, *m_save, *m_playtest;
};
