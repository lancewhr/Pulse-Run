#pragma once

#include <array>
#include <vector>

class QString;

namespace pulse {

inline constexpr int defaultFinishRow = 80;
inline constexpr int maxFinishRow = 512;
inline constexpr float runnerSpeed = 12.75f;
inline constexpr float runnerTempo = runnerSpeed / 8.5f;
inline constexpr float steeringAcceleration = 28.f * runnerTempo * runnerTempo;
inline constexpr float steeringDamping = 7.f * runnerTempo;
inline constexpr float tileHalfWidth = .98f;
inline constexpr float obstacleHalfWidth = .735f;

inline constexpr float rowZ(int row) { return 2.f - row * 4.f; }
inline constexpr float gateZ(int finishRow) { return rowZ(finishRow) + 2.f; }

enum class CellKind { Empty, Gap, Fixed, Moving, Glass };

struct Sweep {
    double startLane = -1;
    double endLane = 1;
    double startBeat = 0;
    double periodBeats = 4;
};

struct CourseCell {
    CellKind kind = CellKind::Empty;
    Sweep motion;
};

using CourseRow = std::array<CourseCell, 3>;

struct RoutePoint {
    int row;
    int lane;
    int throughRow;
};

struct SweepMotion {
    float center;
    float amplitude;
    float angularSpeed;
    float phase;
    float position(double seconds) const;
};

struct Course {
    double bpm = 132;
    double firstBeatOffsetSeconds = 0;
    std::vector<CourseRow> rows = std::vector<CourseRow>(defaultFinishRow);
    std::vector<RoutePoint> referenceRoute;
    bool beatSyncedRunner = false;

    int finishRow() const { return static_cast<int>(rows.size()); }
    float finishZ() const { return gateZ(finishRow()); }
    bool editable(int row) const { return row > 0 && row < finishRow(); }
    const CourseCell &cell(int row, int lane) const { return rows[row][lane + 1]; }
    CourseCell &cell(int row, int lane) { return rows[row][lane + 1]; }
    bool removeRows(int first, int last);

    double beatAt(double seconds) const;
    float forwardSpeed() const { return beatSyncedRunner ? static_cast<float>(5 * bpm / 60) : runnerSpeed; }
    double arrivalBeat(int row) const { return beatAt((2.0 - rowZ(row)) / forwardSpeed()); }
    SweepMotion sweepMotion(const Sweep &move) const;
    float routeTarget(float z) const;
};

const Course &defaultCourse();
QString defaultCourseFile();
const Course &referenceCourse();
QString validateCourse(const Course &course);
bool loadCourse(const QString &path, Course &course, QString &error);
bool saveCourse(const QString &path, const Course &course, QString &error);

} // namespace pulse
