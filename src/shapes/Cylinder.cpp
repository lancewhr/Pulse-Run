#include "Cylinder.h"
#include <algorithm>
#include <numbers>
#include <cmath>

void Cylinder::updateParams(int param1, int param2) {
    m_vertexData = std::vector<float>();
    m_param1 = param1;
    m_param2 = param2;
    setVertexData();
}


void Cylinder::setVertexData() {
    // TODO for Project 5: Lights, Camera
    const int rings = std::max(1, m_param1);
    const int wedges = std::max(3, m_param2);
    m_vertexData.reserve(static_cast<size_t>(wedges) * (18 * rings - 6) * 6);
    auto vertex = [this](glm::vec3 p, glm::vec3 n) {
        insertVec3(m_vertexData, p);
        insertVec3(m_vertexData, n);
    };
    for (int wedge = 0; wedge < wedges; ++wedge) {
        float a = 2.f * std::numbers::pi_v<float> * wedge / wedges;
        float b = wedge + 1 == wedges ? 0.f : 2.f * std::numbers::pi_v<float> * (wedge + 1) / wedges;
        glm::vec3 n0(std::cos(a), 0.f, std::sin(a));
        glm::vec3 n1(std::cos(b), 0.f, std::sin(b));
        for (int row = 0; row < rings; ++row) {
            float y0 = 0.5f - float(row) / rings;
            float y1 = 0.5f - float(row + 1) / rings;
            glm::vec3 p0 = m_radius * n0 + glm::vec3(0, y0, 0);
            glm::vec3 p1 = m_radius * n1 + glm::vec3(0, y0, 0);
            glm::vec3 p2 = m_radius * n0 + glm::vec3(0, y1, 0);
            glm::vec3 p3 = m_radius * n1 + glm::vec3(0, y1, 0);
            vertex(p1, n1); vertex(p3, n1); vertex(p0, n0);
            vertex(p0, n0); vertex(p3, n1); vertex(p2, n0);
            float inner = m_radius * row / rings;
            float outer = m_radius * (row + 1) / rings;
            for (int cap : {-1, 1}) {
                glm::vec3 normal(0, cap, 0), center(0, cap * 0.5f, 0);
                glm::vec3 i0 = center + inner * n0, i1 = center + inner * n1;
                glm::vec3 o0 = center + outer * n0, o1 = center + outer * n1;
                if (cap == 1) {
                    if (row > 0) { vertex(i0, normal); vertex(i1, normal); vertex(o0, normal); }
                    vertex(o0, normal); vertex(i1, normal); vertex(o1, normal);
                } else {
                    if (row > 0) { vertex(i0, normal); vertex(o0, normal); vertex(i1, normal); }
                    vertex(o0, normal); vertex(o1, normal); vertex(i1, normal);
                }
            }
        }
    }
}

// Inserts a glm::vec3 into a vector of floats.
// This will come in handy if you want to take advantage of vectors to build your shape!
void Cylinder::insertVec3(std::vector<float> &data, glm::vec3 v) {
    data.push_back(v.x);
    data.push_back(v.y);
    data.push_back(v.z);
}
