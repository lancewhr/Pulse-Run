#include "camera.h"
#include <algorithm>
#include <cmath>

glm::mat3 Camera::rotation(float angle, glm::vec3 axis) {
    if (glm::dot(axis, axis) < 1e-12f) return glm::mat3(1.f);
    axis = glm::normalize(axis);
    const float c = std::cos(angle), s = std::sin(angle);
    glm::mat3 crossMatrix(0.f);
    crossMatrix[0] = glm::vec3(0, axis.z, -axis.y);
    crossMatrix[1] = glm::vec3(-axis.z, 0, axis.x);
    crossMatrix[2] = glm::vec3(axis.y, -axis.x, 0);
    return c * glm::mat3(1.f) + (1.f - c) * glm::outerProduct(axis, axis) + s * crossMatrix;
}

void Camera::setData(const SceneCameraData &data) {
    m_position = glm::vec3(data.pos);
    m_look = glm::normalize(glm::vec3(data.look));
    m_up = glm::normalize(glm::vec3(data.up));
    m_heightAngle = data.heightAngle;
    updateView();
}

glm::vec3 Camera::right() const {
    return glm::normalize(glm::cross(m_look, m_up));
}

void Camera::updateView() {
    const glm::vec3 w = -m_look;
    const glm::vec3 v = glm::normalize(m_up - glm::dot(m_up, w) * w);
    const glm::vec3 u = glm::cross(v, w);
    glm::mat4 rotationMatrix(1.f);
    rotationMatrix[0] = glm::vec4(u.x, v.x, w.x, 0);
    rotationMatrix[1] = glm::vec4(u.y, v.y, w.y, 0);
    rotationMatrix[2] = glm::vec4(u.z, v.z, w.z, 0);
    glm::mat4 translation(1.f);
    translation[3] = glm::vec4(-m_position, 1);
    m_view = rotationMatrix * translation;
}

void Camera::setProjection(int width, int height, float nearPlane, float farPlane) {
    const float near = std::max(nearPlane, 0.001f);
    const float far = std::max(farPlane, near + 0.001f);
    const float halfHeight = std::tan(m_heightAngle * 0.5f);
    const float aspect = float(std::max(width, 1)) / std::max(height, 1);
    glm::mat4 scale(1.f);
    scale[0][0] = 1.f / (far * aspect * halfHeight);
    scale[1][1] = 1.f / (far * halfHeight);
    scale[2][2] = 1.f / far;
    const float c = -near / far;
    glm::mat4 unhinge(0.f);
    unhinge[0][0] = unhinge[1][1] = 1.f;
    unhinge[2][2] = 1.f / (1.f + c);
    unhinge[3][2] = -c / (1.f + c);
    unhinge[2][3] = -1.f;
    glm::mat4 remap(1.f);
    remap[2][2] = -2.f;
    remap[3][2] = -1.f;
    m_projection = remap * unhinge * scale;
}

void Camera::move(const glm::vec3 &offset) {
    m_position += offset;
    updateView();
}

void Camera::rotate(float yaw, float pitch) {
    glm::mat3 yawRotation = rotation(yaw, glm::vec3(0, 1, 0));
    m_look = glm::normalize(yawRotation * m_look);
    m_up = glm::normalize(yawRotation * m_up);
    glm::mat3 pitchRotation = rotation(pitch, right());
    m_look = glm::normalize(pitchRotation * m_look);
    m_up = glm::normalize(pitchRotation * m_up);
    updateView();
}
