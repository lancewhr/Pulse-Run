#include "camerapath.h"
#include "utils/graphicsmath.h"

#include <array>
#include <glm/common.hpp>

namespace {

// a start point, two handles, and an end point.
using Curve = std::array<glm::vec3, 4>;

struct Segment {
    Curve position;
    Curve target; // target is a point in world space
};

const Segment orbit = {
    Curve{{{3.8f, 3.2f, 7.f}, {7.f, 4.5f, 4.f}, {6.f, 3.3f, -0.5f}, {2.f, 2.5f, -2.f}}},
    Curve{{{-0.6f, 0.6f, -1.1f}, {-0.5f, 0.3f, -1.9f}, {0.3f, 0.4f, -2.f}, {1.f, 0.8f, -2.3f}}}
};

constexpr float courseJoin = 0.6f; // join in eased path progress

const Segment courseFirst = {
    Curve{{{18.f, 32.f, -285.f}, {24.f, 35.f, -190.f}, {9.f, 18.f, -70.f}, {6.f, 12.f, -30.f}}},
    Curve{{{0.f, 0.f, -300.f}, {0.f, 0.f, -210.f}, {0.f, .2f, -100.f}, {0.f, .5f, -54.f}}}
};

const Segment courseSecond = {
    Curve{{courseFirst.position[3], {4.f, 8.f, -10.f/3.f},
           {0.f, 7.f, 12.f}, {0.f, 6.4501f, 12.f}}},
    Curve{{courseFirst.target[3], {0.f, .7f, -70.f/3.f}, {0.f, .7001f, -2.f}, {0.f, .7001f, -2.f}}}
};

glm::vec3 evaluate(const Curve &curve, float t) {
    // repeated interpolation between adjacent points
    const glm::vec3 a = GraphicsMath::mix(curve[0], curve[1], t);
    const glm::vec3 b = GraphicsMath::mix(curve[1], curve[2], t);
    const glm::vec3 c = GraphicsMath::mix(curve[2], curve[3], t);
    return GraphicsMath::mix(GraphicsMath::mix(a, b, t), GraphicsMath::mix(b, c, t), t);
}

CameraPose evaluate(const Segment &segment, float t) {
    return {evaluate(segment.position, t), evaluate(segment.target, t)};
}

} // namespace

// debug

void CameraPath::start(CameraPathPreset preset, float finishShift) {
    m_preset = preset;
    m_finishShift = finishShift;
    m_progress = m_followElapsed = 0.f;
    m_state = State::Playing;
}

void CameraPath::stop() {
    m_state = State::Idle;
}

void CameraPath::togglePause() {
    if (m_state == State::Playing) {
        m_state = State::Paused;
    } else if (m_state == State::Paused) {
        m_state = State::Playing;
    }
}

void CameraPath::advance(float deltaTime, float duration) {
    if (m_state != State::Playing || deltaTime <= 0.f || duration <= 0.f) {
        return;
    }

    const float remaining = (1.f - m_progress) * duration;
    if (deltaTime < remaining) {
        m_progress = glm::min(m_progress + deltaTime / duration, 1.f);
        return;
    }

    m_progress = 1.f;
    if (m_preset == CameraPathPreset::Course) {
        // carry any time left in this tick into the follow phase
        m_followElapsed += deltaTime - remaining;
    } else {
        m_state = State::Finished;
    }
}

float CameraPath::handoffBlend() const {
    return glm::smoothstep(0.f, handoffDuration, m_followElapsed);
}

CameraPose CameraPath::pose(const glm::vec3 &playerPosition) const {
    const float t = glm::smoothstep(0.f, 1.f, m_progress);
    if (m_preset == CameraPathPreset::Orbit) {
        return evaluate(orbit, t);
    }
    if (t < courseJoin) {
        const float firstProgress = t / courseJoin;
        auto pose = evaluate(courseFirst, firstProgress);
        const float shift = m_finishShift * (1.f - glm::smoothstep(0.f, 1.f, firstProgress));
        pose.position.z += shift;
        pose.target.z += shift;
        return pose;
    }

    const CameraPose cinematic = evaluate(courseSecond, (t - courseJoin) / (1.f - courseJoin));
    const CameraPose follow{playerPosition + glm::vec3(0.f, 6.f, 10.f),
                            playerPosition + glm::vec3(0.f, .25f, -4.f)};

    const float blend = handoffBlend();
    return {GraphicsMath::mix(cinematic.position, follow.position, blend),
            GraphicsMath::mix(cinematic.target, follow.target, blend)};
}
