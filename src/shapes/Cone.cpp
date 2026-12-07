#include "Cone.h"
#include <algorithm>

void Cone::updateParams(int param1, int param2) {
    m_vertexData.clear();
    m_vertexData.reserve(18 * static_cast<size_t>(std::max(3, param2)) * (4 * std::max(1, param1) - 2));
    m_param1 = param1;
    m_param2 = param2;
    setVertexData();
}

// Task 8: create function(s) to make tiles which you can call later on
// Note: Consider your makeTile() functions from Sphere and Cube
void Cone::makeCapTile(glm::vec3 topLeft, glm::vec3 topRight,
                       glm::vec3 bottomLeft, glm::vec3 bottomRight) {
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
            insertVec3(m_vertexData, glm::vec3(0.f, -1.f, 0.f));
        }
    }
}

void Cone::makeSlopeTile(glm::vec3 topLeft, glm::vec3 topRight,
                         glm::vec3 bottomLeft, glm::vec3 bottomRight) {
    auto normal = [](glm::vec3 point) {
        return glm::normalize(glm::vec3(2.f * point.x,
                                        -0.25f * (2.f * point.y - 1.f),
                                        2.f * point.z));
    };
    glm::vec3 vertices[] = {topLeft, bottomLeft, topRight,
                            topRight, bottomLeft, bottomRight};
    for (int i = 0; i < 6; i += 3) {
        glm::vec3 area = glm::cross(vertices[i + 1] - vertices[i],
                                     vertices[i + 2] - vertices[i]);
        if (glm::dot(area, area) == 0.f) {
            continue;
        }
        for (int j = 0; j < 3; ++j) {
            glm::vec3 vertex = vertices[i + j];
            glm::vec3 vertexNormal = vertex.y == 0.5f
                ? glm::normalize(normal(bottomLeft) + normal(bottomRight))
                : normal(vertex);
            insertVec3(m_vertexData, vertex);
            insertVec3(m_vertexData, vertexNormal);
        }
    }
}

void Cone::makeCapSlice(float currentTheta, float nextTheta){
    // Task 8: create a slice of the cap face using your
    //         make tile function(s)
    // Note: think about how param 1 comes into play here!
    int subdivisions = m_param1 < 1 ? 1 : m_param1;
    for (int ring = 0; ring < subdivisions; ++ring) {
        float innerRadius = m_radius * float(ring) / float(subdivisions);
        float outerRadius = m_radius * float(ring + 1) / float(subdivisions);
        makeCapTile(
            glm::vec3(innerRadius * glm::cos(currentTheta), -0.5f, innerRadius * glm::sin(currentTheta)),
            glm::vec3(innerRadius * glm::cos(nextTheta), -0.5f, innerRadius * glm::sin(nextTheta)),
            glm::vec3(outerRadius * glm::cos(currentTheta), -0.5f, outerRadius * glm::sin(currentTheta)),
            glm::vec3(outerRadius * glm::cos(nextTheta), -0.5f, outerRadius * glm::sin(nextTheta)));
    }
}

void Cone::makeSlopeSlice(float currentTheta, float nextTheta){
    // Task 9: create a single sloped face using your make
    //         tile function(s)
    // Note: think about how param 1 comes into play here!
    int subdivisions = m_param1 < 1 ? 1 : m_param1;
    auto point = [this, subdivisions](int row, float theta) {
        float t = float(row) / float(subdivisions);
        float radius = m_radius * t;
        return glm::vec3(radius * glm::cos(theta), 0.5f - t,
                         radius * glm::sin(theta));
    };
    for (int row = 0; row < subdivisions; ++row) {
        makeSlopeTile(point(row, nextTheta), point(row, currentTheta),
                      point(row + 1, nextTheta), point(row + 1, currentTheta));
    }

}

void Cone::makeWedge(float currentTheta, float nextTheta) {
    // Task 10: create a single wedge of the Cone using the
    //          makeCapSlice() and makeSlopeSlice() functions you
    //          implemented in Task 5
    makeCapSlice(currentTheta, nextTheta);
    makeSlopeSlice(currentTheta, nextTheta);
}

void Cone::setVertexData() {
    // Task 10: create a full cone using the makeWedge() function you
    //          just implemented
    // Note: think about how param 2 comes into play here!
    int wedges = m_param2 < 3 ? 3 : m_param2;
    float thetaStep = glm::radians(360.f / float(wedges));
    for (int wedge = 0; wedge < wedges; ++wedge) {
        float currentTheta = float(wedge) * thetaStep;
        float nextTheta = wedge + 1 == wedges ? 0.f : float(wedge + 1) * thetaStep;
        makeWedge(currentTheta, nextTheta);
    }
}

// Inserts a glm::vec3 into a vector of floats.
// This will come in handy if you want to take advantage of vectors to build your shape!
void Cone::insertVec3(std::vector<float> &data, glm::vec3 v) {
    data.push_back(v.x);
    data.push_back(v.y);
    data.push_back(v.z);
}
