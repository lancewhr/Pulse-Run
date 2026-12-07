#pragma once

#include <glm/vec3.hpp>

struct CameraPose {
    glm::vec3 position;
    glm::vec3 target;
};

enum class CameraPathPreset { Orbit, Course };

class CameraPath {
public:
    enum class State { Idle, Playing, Paused, Finished };

    void start(CameraPathPreset preset);
    void stop();
    void togglePause();
    void advance(float deltaTime, float duration);

    State state() const { return m_state; }
    float followElapsed() const { return m_followElapsed; }
    CameraPose pose(const glm::vec3 &playerPosition) const;

private:
    CameraPathPreset m_preset = CameraPathPreset::Orbit;
    State m_state = State::Idle;
    float m_progress = 0.f;
    float m_followElapsed = 0.f;
};
