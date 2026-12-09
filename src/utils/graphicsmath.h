#pragma once

#include <cmath>
#include <glm/glm.hpp>

namespace GraphicsMath {

inline glm::mat4 viewFromDirection(const glm::vec3 &eye, const glm::vec3 &direction,
                                   const glm::vec3 &up) {
    const glm::vec3 w = glm::normalize(-direction);
    const glm::vec3 v = glm::normalize(up - glm::dot(up, w) * w);
    const glm::vec3 u = glm::cross(v, w);

    return glm::mat4(
        glm::vec4(u.x, v.x, w.x, 0.f),
        glm::vec4(u.y, v.y, w.y, 0.f),
        glm::vec4(u.z, v.z, w.z, 0.f),
        glm::vec4(-glm::dot(u, eye), -glm::dot(v, eye), -glm::dot(w, eye), 1.f)
    );
}

inline glm::mat4 lookAt(const glm::vec3 &eye, const glm::vec3 &center, const glm::vec3 &up) {
    return viewFromDirection(eye, center - eye, up);
}

inline glm::vec3 reflect(const glm::vec3 &incident, const glm::vec3 &normal) {
    return incident - 2.f * glm::dot(normal, incident) * normal;
}

inline glm::mat4 perspective(float verticalFov, float aspectRatio, float nearPlane, float farPlane) {
    const float focalScale = 1.f / std::tan(verticalFov / 2.f);
    const float depth = farPlane - nearPlane;
    glm::mat4 projection(0.f);

    projection[0][0] = focalScale / aspectRatio;
    projection[1][1] = focalScale;
    projection[2][2] = -(farPlane + nearPlane) / depth;
    projection[2][3] = -1.f;
    projection[3][2] = -2.f * nearPlane * farPlane / depth;
    return projection;
}

inline float mix(float start, float end, float t) {
    return start * (1.f - t) + end * t;
}

inline glm::vec3 mix(const glm::vec3 &start, const glm::vec3 &end, float t) {
    return start * (1.f - t) + end * t;
}

inline float distance(const glm::vec3 &first, const glm::vec3 &second) {
    return glm::length(first - second);
}

inline glm::mat4 scale(const glm::mat4 &matrix, const glm::vec3 &factors) {
    return glm::mat4(matrix[0] * factors.x, matrix[1] * factors.y, matrix[2] * factors.z,
                     matrix[3]);
}

inline glm::mat4 rotate(const glm::mat4 &matrix, float angle, const glm::vec3 &axis) {
    if (glm::dot(axis, axis) == 0.f) {
        return matrix;
    }

    const glm::vec3 unit = glm::normalize(axis);
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    const glm::vec3 complement = (1.f - cosine) * unit;
    const glm::mat4 rotation(
        glm::vec4(cosine + complement.x * unit.x,
                  complement.x * unit.y + sine * unit.z,
                  complement.x * unit.z - sine * unit.y, 0.f),
        glm::vec4(complement.y * unit.x - sine * unit.z,
                  cosine + complement.y * unit.y,
                  complement.y * unit.z + sine * unit.x, 0.f),
        glm::vec4(complement.z * unit.x + sine * unit.y,
                  complement.z * unit.y - sine * unit.x,
                  cosine + complement.z * unit.z, 0.f),
        glm::vec4(0.f, 0.f, 0.f, 1.f)
    );
    return matrix * rotation;
}

inline glm::mat4 translate(const glm::mat4 &matrix, const glm::vec3 &offset) {
    return glm::mat4(matrix[0], matrix[1], matrix[2],
                     matrix[0] * offset.x + matrix[1] * offset.y + matrix[2] * offset.z + matrix[3]);
}

} // namespace GraphicsMath
