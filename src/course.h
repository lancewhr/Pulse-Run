#pragma once
#include <array>
namespace pulse {
enum class Hazard { Gap, Blocks, Sweep, BlockSweep, GapBlock, GapSweep };
enum class SweepTiming { CrossRight, CrossLeft, TurnLeft, TurnRight };
struct CourseEvent {
    int row;
    Hazard kind;
    int safeLane;
    SweepTiming timing = SweepTiming::CrossRight;
    float angularSpeed = 2.85f;
    int fixedLane = -1, movingLane = 1, gapLane = 0;
    float localAmplitude = 1.f;
};
inline constexpr int courseRows = 82;
inline constexpr float finishZ = -316.f;
inline constexpr float runnerSpeed = 12.75f;
inline constexpr float runnerTempo = runnerSpeed / 8.5f;
inline constexpr float steeringAcceleration = 28.f * runnerTempo * runnerTempo;
inline constexpr float steeringDamping = 7.f * runnerTempo;
inline constexpr float sweepAmplitude = 2.f;
inline constexpr int gapRows = 2;
// Independent hazards mix holds, one-lane corrections, reversals and full-width changes.
inline constexpr std::array<CourseEvent, 18> courseEvents{{
    {10, Hazard::Gap, 1},
    {18, Hazard::Blocks, 0},
    {23, Hazard::GapSweep, -1, SweepTiming::TurnRight, 2.4f, -1, 0, 1},
    {28, Hazard::Sweep, -1, SweepTiming::TurnRight, 2.25f},
    {32, Hazard::Sweep, 1, SweepTiming::TurnLeft, 2.6f},
    {35, Hazard::BlockSweep, 0, SweepTiming::TurnRight, 2.5f},
    {39, Hazard::GapBlock, -1, SweepTiming::CrossRight, 2.85f, 1, 1, 0},
    {44, Hazard::Sweep, 1, SweepTiming::TurnLeft, 3.1f},
    {47, Hazard::Sweep, 0, SweepTiming::TurnRight, 2.2f},
    {50, Hazard::BlockSweep, 1, SweepTiming::TurnLeft, 3.f, -1, 0},
    {53, Hazard::Blocks, 0},
    {56, Hazard::Sweep, -1, SweepTiming::CrossRight, 2.7f},
    {60, Hazard::GapSweep, 1, SweepTiming::TurnLeft, 2.7f, -1, 0, -1},
    {65, Hazard::Sweep, -1, SweepTiming::TurnRight, 3.25f},
    {69, Hazard::BlockSweep, 1, SweepTiming::TurnLeft, 2.8f, -1, 0},
    {73, Hazard::Sweep, -1, SweepTiming::TurnRight, 2.9f},
    {77, Hazard::GapBlock, 0, SweepTiming::CrossRight, 2.85f, 1, 1, -1},
    {79, Hazard::Sweep, 0, SweepTiming::TurnRight, 3.3f}
}};
inline constexpr float rowZ(int row) { return 2.f - row * 4.f; }
inline constexpr bool hasGap(Hazard kind) {
    return kind == Hazard::Gap || kind == Hazard::GapBlock || kind == Hazard::GapSweep;
}
inline constexpr bool hasMover(Hazard kind) {
    return kind == Hazard::Sweep || kind == Hazard::BlockSweep || kind == Hazard::GapSweep;
}
inline constexpr float moverCenterX(const CourseEvent &event) {
    if (event.kind == Hazard::Sweep) return 0;
    const int excludedLane = event.kind == Hazard::BlockSweep ? event.fixedLane : event.gapLane;
    return -static_cast<float>(excludedLane);
}
inline constexpr bool missingTile(int row, int lane) {
    for (const auto &event : courseEvents)
        if (row >= event.row && row < event.row + gapRows && hasGap(event.kind)) {
            if (event.kind == Hazard::Gap ? lane != event.safeLane : lane == event.gapLane)
                return true;
        }
    return false;
}
inline float sweepPhase(const CourseEvent &event) {
    // Each sweeper has its own crossing direction, turning side and movement frequency.
    const float arrival = event.row * 4.f / runnerSpeed;
    float crossing = 0;
    switch (event.timing) {
    case SweepTiming::CrossRight: crossing = 0; break;
    case SweepTiming::CrossLeft: crossing = 3.14159265f; break;
    case SweepTiming::TurnLeft: crossing = -1.57079633f; break;
    case SweepTiming::TurnRight: crossing = 1.57079633f; break;
    }
    return crossing - event.angularSpeed * arrival;
}
// Reference targets for validation only; gameplay never steers the player automatically.
inline float routeTarget(float z) {
    for (const auto &event : courseEvents) {
        const float clearance = hasGap(event.kind) ? (gapRows - 1) * 4.f + 2.6f : 1.3f;
        if (z > rowZ(event.row) - clearance) return event.safeLane * 2.f;
    }
    return courseEvents.back().safeLane * 2.f;
}
}
