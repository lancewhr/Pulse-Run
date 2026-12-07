#pragma once

#include "utils/scenedata.h"

class Camera {
public:
    void setData(const SceneCameraData &data);
    void setProjection(int width, int height, float nearPlane, float farPlane);
    void move(const glm::vec3 &offset);
    void rotate(float yaw, float pitch);
    const glm::mat4 &view() const { return m_view; }
    const glm::mat4 &projection() const { return m_projection; }
    glm::vec3 position() const { return m_position; }
    glm::vec3 look() const { return m_look; }
    glm::vec3 right() const;
    static glm::mat3 rotation(float angle, glm::vec3 axis);

private:
    void updateView();
    glm::vec3 m_position{0, 0, 0};
    glm::vec3 m_look{0, 0, -1};
    glm::vec3 m_up{0, 1, 0};
    float m_heightAngle = 0.785398163f;
    glm::mat4 m_view{1.f};
    glm::mat4 m_projection{1.f};
};
