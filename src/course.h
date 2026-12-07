#pragma once
#include <array>
namespace pulse {
struct CourseGate { int row, safeLane; };
inline constexpr int courseRows = 82;
inline constexpr float finishZ = -316.f;
// Row spacing shrinks toward the finish. Each gate leaves its safe lane supported.
inline constexpr std::array<CourseGate, 16> courseGates{{
    {10,1}, {19,0}, {27,-1}, {34,1}, {40,0}, {46,-1},
    {51,0}, {56,1}, {61,0}, {65,-1}, {69,1}, {72,0},
    {75,-1}, {77,0}, {79,1}, {81,1}
}};
inline float routeTarget(float z) {
    for (const auto &gate : courseGates)
        if (z > 2.f - gate.row * 4.f - 3.f) return gate.safeLane * 2.f;
    return 2.f;
}
}
