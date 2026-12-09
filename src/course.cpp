#include "course.h"
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

static void initCourseResource() { Q_INIT_RESOURCE(CourseData); }

namespace pulse {
namespace {

constexpr std::array cellNames{"empty", "gap", "fixed", "moving", "glass"};

double number(const QJsonObject &object, const char *key) {
    return object.value(QLatin1String(key)).toDouble(std::numeric_limits<double>::quiet_NaN());
}

bool inRange(double value, double low, double high) {
    return low <= value && value <= high;
}

int integer(const QJsonObject &object, const char *key, int low, int high) {
    const double value = number(object, key);
    if (!inRange(value, low, high) || std::trunc(value) != value)
        throw std::runtime_error(QString("Invalid %1").arg(QLatin1String(key)).toStdString());
    return static_cast<int>(value);
}

Sweep readSweep(const QJsonObject &object) {
    return {number(object, "startLane"), number(object, "endLane"),
            number(object, "startBeat"), number(object, "periodBeats")};
}

void putLegacyCell(Course &course, int row, int lane, CourseCell cell) {
    auto &target = course.cell(row, lane);
    if (target.kind != CellKind::Empty) {
        // Legacy gaps already occupy two rows and can overlap another gap of the same kind.
        if (target.kind == CellKind::Gap && cell.kind == CellKind::Gap) return;
        throw std::runtime_error(QString("Row %1, lane %2 already has an obstacle").arg(row).arg(lane).toStdString());
    }
    target = cell;
}

void readCells(const QJsonObject &root, Course &course) {
    course.rows.resize(integer(root, "finishRow", 2, maxFinishRow));
    if (!root.value("cells").isArray()) throw std::runtime_error("Expected a cells array");
    for (const auto value : root.value("cells").toArray()) {
        const auto object = value.toObject();
        const int row = integer(object, "row", 1, course.finishRow() - 1);
        const int lane = integer(object, "lane", -1, 1);
        const auto type = object.value("type").toString();
        const auto name = std::ranges::find_if(cellNames, [&](const char *candidate) {
            return type == QLatin1String(candidate);
        });
        if (name == cellNames.begin() || name == cellNames.end()) throw std::runtime_error("Unknown cell type");
        const auto kind = static_cast<CellKind>(name - cellNames.begin());
        if (course.cell(row, lane).kind != CellKind::Empty)
            throw std::runtime_error(QString("Duplicate cell in row %1, lane %2").arg(row).arg(lane).toStdString());
        course.cell(row, lane) = {kind, kind == CellKind::Moving ? readSweep(object.value("motion").toObject()) : Sweep{}};
    }
    if (root.contains("referenceRoute") && !root.value("referenceRoute").isArray())
        throw std::runtime_error("Expected a referenceRoute array");
    for (const auto value : root.value("referenceRoute").toArray()) {
        const auto object = value.toObject();
        const int row = integer(object, "row", 1, course.finishRow() - 1);
        const int lane = integer(object, "lane", -1, 1);
        const int through = object.contains("throughRow")
            ? integer(object, "throughRow", row, course.finishRow() - 1) : row;
        course.referenceRoute.push_back({row, lane, through});
    }
}

// Open files saved by the row-based editor. Each legacy gap becomes two editable cells per lane.
void readLegacyEvents(const QJsonObject &root, Course &course) {
    if (!root.value("events").isArray()) throw std::runtime_error("Expected an events array");
    for (const auto value : root.value("events").toArray()) {
        const auto object = value.toObject();
        const int row = integer(object, "row", 1, course.finishRow() - 1);
        const int lane = integer(object, "safeLane", -1, 1);
        const auto type = object.value("type").toString();
        const bool gap = type == "gap" || type == "gapBlock" || type == "gapSweep";
        const bool fixed = type == "blocks" || type == "gapBlock" || type == "blockSweep";
        const bool moving = type == "sweep" || type == "gapSweep" || type == "blockSweep";
        if (!gap && !fixed && !moving) throw std::runtime_error("Unknown legacy obstacle type");
        const int through = row + (gap ? 1 : 0);
        if (through >= course.finishRow()) throw std::runtime_error("Legacy gap extends past the finish");
        const int gapLane = gap && type != "gap" ? integer(object, "gapLane", -1, 1) : 0;
        const int fixedLane = fixed && type != "blocks" ? integer(object, "fixedLane", -1, 1) : 0;
        for (int column = -1; column <= 1; ++column) {
            if (gap && (type == "gap" ? column != lane : column == gapLane)) {
                putLegacyCell(course, row, column, {CellKind::Gap, {}});
                putLegacyCell(course, through, column, {CellKind::Gap, {}});
            }
            if (fixed && (type == "blocks" ? column != lane : column == fixedLane))
                putLegacyCell(course, row, column, {CellKind::Fixed, {}});
        }
        if (moving) {
            const auto move = readSweep(object.value("motion").toObject());
            if (!inRange(move.startLane, -1, 1)) throw std::runtime_error("Invalid sweep startLane");
            int anchor = static_cast<int>(std::round(move.startLane));
            if (fixed || gap)
                for (int column = -1; column <= 1; ++column)
                    if (column != lane && course.cell(row, column).kind == CellKind::Empty) anchor = column;
            putLegacyCell(course, row, anchor, {CellKind::Moving, move});
        }
        course.referenceRoute.push_back({row, lane, through});
    }
}

} // namespace

double Course::beatAt(double seconds) const { return (seconds - firstBeatOffsetSeconds) * bpm / 60; }

bool Course::removeRows(int first, int last) {
    const int count = last - first + 1;
    if (!editable(first) || !editable(last) || count <= 0 || finishRow() - count < 2) return false;
    rows.erase(rows.begin() + first, rows.begin() + last + 1);
    std::erase_if(referenceRoute, [=](const RoutePoint &point) { return point.row >= first && point.row <= last; });
    for (auto &point : referenceRoute) {
        if (point.row > last) point.row -= count;
        point.throughRow -= std::clamp(point.throughRow - first + 1, 0, count);
    }
    return true;
}

SweepMotion Course::sweepMotion(const Sweep &move) const {
    const double speed = 2 * std::numbers::pi * bpm / (60 * move.periodBeats);
    const double start = firstBeatOffsetSeconds + move.startBeat * 60 / bpm;
    const double phase = std::remainder(-std::numbers::pi / 2 - speed * start, 2 * std::numbers::pi);
    return {static_cast<float>(move.startLane + move.endLane), static_cast<float>(move.endLane - move.startLane),
            static_cast<float>(speed), static_cast<float>(phase)};
}

float SweepMotion::position(double seconds) const {
    return center + amplitude * std::sin(static_cast<float>(seconds * angularSpeed + phase));
}

// Used by validation and capture. Normal gameplay never steers toward these lanes.
float Course::routeTarget(float z) const {
    for (const auto &point : referenceRoute) {
        const float clearance = point.throughRow == point.row ? 1.3f : 2.6f;
        if (z > rowZ(point.throughRow) - clearance) return point.lane * 2.f;
    }
    return referenceRoute.empty() ? 0.f : referenceRoute.back().lane * 2.f;
}

QString validateCourse(const Course &course) {
    if (!inRange(course.bpm, 20, 400)) return "BPM must be between 20 and 400.";
    if (!inRange(course.firstBeatOffsetSeconds, -30, 30)) return "Beat offset must be between -30 and 30 seconds.";
    if (course.finishRow() < 2 || course.finishRow() > maxFinishRow) return "Invalid number of rows.";
    if (std::ranges::any_of(course.rows.front(), [](const CourseCell &cell) { return cell.kind != CellKind::Empty; }))
        return "The starting row must be clear.";
    for (int row = 1; row < course.finishRow(); ++row) {
        for (int lane = -1; lane <= 1; ++lane) {
            const auto &cell = course.cell(row, lane);
            if (cell.kind != CellKind::Moving) continue;
            const auto atRow = QString("Row %1: ").arg(row);
            const auto &motion = cell.motion;
            if (!inRange(motion.startLane, -1, 1) || !inRange(motion.endLane, -1, 1) ||
                std::abs(motion.startLane - motion.endLane) < .01 - 1e-9)
                return atRow + "Set two different sweep endpoints on the track.";
            if (!inRange(motion.startBeat, -1024, 1024) || !inRange(motion.periodBeats, .25, 64))
                return atRow + "Set a start beat from -1024 to 1024 and a loop of .25 to 64 beats.";
            const double left = 2 * std::min(motion.startLane, motion.endLane) - obstacleHalfWidth;
            const double right = 2 * std::max(motion.startLane, motion.endLane) + obstacleHalfWidth;
            for (int other = -1; other <= 1; ++other) {
                const auto kind = course.cell(row, other).kind;
                const float x = other * 2.f;
                if (kind == CellKind::Gap && right > x - tileHalfWidth && left < x + tileHalfWidth)
                    return atRow + "The sweep crosses a gap.";
                if (kind == CellKind::Fixed && right > x - obstacleHalfWidth && left < x + obstacleHalfWidth)
                    return atRow + "The sweep crosses a fixed block.";
            }
        }
    }
    return {};
}

bool loadCourse(const QString &path, Course &course, QString &error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    QJsonParseError parse;
    const auto root = QJsonDocument::fromJson(file.readAll(), &parse).object();
    if (parse.error != QJsonParseError::NoError) {
        error = parse.errorString();
        return false;
    }
    Course candidate;
    candidate.bpm = number(root, "bpm");
    candidate.firstBeatOffsetSeconds = number(root, "firstBeatOffsetSeconds");
    candidate.beatSyncedRunner = root.value("beatSyncedRunner").toBool();
    try {
        const double version = number(root, "version");
        if (version == 1) readLegacyEvents(root, candidate);
        else if (version == 2) readCells(root, candidate);
        else throw std::runtime_error("Expected a version 1 or version 2 course");
    } catch (const std::runtime_error &exception) {
        error = QString::fromUtf8(exception.what());
        return false;
    }
    std::ranges::sort(candidate.referenceRoute, {}, &RoutePoint::row);
    error = validateCourse(candidate);
    if (!error.isEmpty()) return false;
    course = std::move(candidate);
    return true;
}

bool saveCourse(const QString &path, const Course &course, QString &error) {
    error = validateCourse(course);
    if (!error.isEmpty()) return false;
    QJsonArray cells;
    for (int row = 1; row < course.finishRow(); ++row) {
        for (int lane = -1; lane <= 1; ++lane) {
            const auto &cell = course.cell(row, lane);
            if (cell.kind == CellKind::Empty) continue;
            QJsonObject object{{"row", row}, {"lane", lane},
                               {"type", QLatin1String(cellNames[static_cast<std::size_t>(cell.kind)])}};
            if (cell.kind == CellKind::Moving) {
                const auto &move = cell.motion;
                object["motion"] = QJsonObject{{"startLane", move.startLane}, {"endLane", move.endLane},
                                              {"startBeat", move.startBeat}, {"periodBeats", move.periodBeats}};
            }
            cells.append(object);
        }
    }
    QJsonArray route;
    for (const auto &point : course.referenceRoute) {
        QJsonObject object{{"row", point.row}, {"lane", point.lane}};
        if (point.throughRow != point.row) object["throughRow"] = point.throughRow;
        route.append(object);
    }
    const auto data = QJsonDocument(QJsonObject{{"version", 2}, {"finishRow", course.finishRow()},
        {"bpm", course.bpm}, {"firstBeatOffsetSeconds", course.firstBeatOffsetSeconds},
        {"beatSyncedRunner", course.beatSyncedRunner},
        {"cells", cells}, {"referenceRoute", route}}).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

namespace {
struct DefaultCourse {
    Course course;
    QString path;
};

const DefaultCourse &startupCourse() {
    static const DefaultCourse result = [] {
        DefaultCourse result;
        QString error;
        const QString path = QString::fromUtf8(PULSE_SOURCE_COURSE);
        if (QFile::exists(path)) {
            if (loadCourse(path, result.course, error)) {
                result.path = path;
                return result;
            }
            qWarning().noquote() << "Could not open editable course:" << error;
        }
        initCourseResource();
        if (!loadCourse(":/levels/course.json", result.course, error))
            throw std::runtime_error(error.toStdString());
        return result;
    }();
    return result;
}
} // namespace

const Course &defaultCourse() { return startupCourse().course; }
QString defaultCourseFile() { return startupCourse().path; }

const Course &referenceCourse() {
    static const Course course = [] {
        initCourseResource();
        Course result;
        QString error;
        if (!loadCourse(":/levels/main.json", result, error))
            throw std::runtime_error(error.toStdString());
        return result;
    }();
    return course;
}

} // namespace pulse
