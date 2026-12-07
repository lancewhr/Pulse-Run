#include "Sphere.h"
#include <algorithm>

void Sphere::updateParams(int param1, int param2) {
    m_vertexData.clear();
    m_vertexData.reserve(36 * static_cast<size_t>(std::max(3, param2)) * (std::max(2, param1) - 1));
    m_param1 = param1;
    m_param2 = param2;
    setVertexData();
}

void Sphere::makeTile(glm::vec3 topLeft,
                      glm::vec3 topRight,
                      glm::vec3 bottomLeft,
                      glm::vec3 bottomRight) {
    // Task 5: Implement the makeTile() function for a Sphere
    // Note: this function is very similar to the makeTile() function for Cube,
    //       but the normals are calculated in a different way!
    glm::vec3 vertices[] = {topLeft, bottomLeft, topRight,
                            topRight, bottomLeft, bottomRight};
    for (int i = 0; i < 6; i += 3) {
        glm::vec3 area = glm::cross(vertices[i + 1] - vertices[i],
                                     vertices[i + 2] - vertices[i]);
        if (glm::dot(area, area) == 0.f) {
            continue;
        }
        for (int j = 0; j < 3; ++j) {
            insertVec3(m_vertexData, vertices[i + j]);
            insertVec3(m_vertexData, glm::normalize(vertices[i + j]));
        }
    }
}

void Sphere::makeWedge(float currentTheta, float nextTheta) {
    // Task 6: create a single wedge of the sphere using the
    //         makeTile() function you implemented in Task 5
    // Note: think about how param 1 comes into play here!
    int subdivisions = m_param1 < 2 ? 2 : m_param1;
    auto point = [this, subdivisions](int row, float theta) {
        if (row == 0) {
            return glm::vec3(0.f, m_radius, 0.f);
        }
        if (row == subdivisions) {
            return glm::vec3(0.f, -m_radius, 0.f);
        }
        float phi = glm::radians(180.f * float(row) / float(subdivisions));
        return glm::vec3(m_radius * glm::sin(phi) * glm::cos(theta),
                         m_radius * glm::cos(phi),
                         -m_radius * glm::sin(phi) * glm::sin(theta));
    };
    for (int row = 0; row < subdivisions; ++row) {
        makeTile(point(row, currentTheta), point(row, nextTheta),
                 point(row + 1, currentTheta), point(row + 1, nextTheta));
    }
}

void Sphere::makeSphere() {
    // Task 7: create a full sphere using the makeWedge() function you
    //         implemented in Task 6
    // Note: think about how param 2 comes into play here!
    int wedges = m_param2 < 3 ? 3 : m_param2;
    float thetaStep = glm::radians(360.f / float(wedges));
    for (int wedge = 0; wedge < wedges; ++wedge) {
        float currentTheta = float(wedge) * thetaStep;
        float nextTheta = wedge + 1 == wedges ? 0.f : float(wedge + 1) * thetaStep;
        makeWedge(currentTheta, nextTheta);
    }
}

void Sphere::setVertexData() {
    // Uncomment these lines to make a wedge for Task 6, then comment them out for Task 7:

    // float thetaStep = glm::radians(360.f / m_param2);
    // float currentTheta = 0 * thetaStep;
    // float nextTheta = 1 * thetaStep;
    // makeWedge(currentTheta, nextTheta);

    // Uncomment these lines to make sphere for Task 7:

    makeSphere();
}

// Inserts a glm::vec3 into a vector of floats.
// This will come in handy if you want to take advantage of vectors to build your shape!
void Sphere::insertVec3(std::vector<float> &data, glm::vec3 v) {
    data.push_back(v.x);
    data.push_back(v.y);
    data.push_back(v.z);
}
