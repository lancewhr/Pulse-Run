#include "Cube.h"
#include "Cone.h"
#include <algorithm>

std::vector<float> Cube::generateSpikedShape() const {
    constexpr int spikesPerSide = 3;
    constexpr int spikeSides = 6;
    constexpr float spikeSpacing = .29f;
    constexpr glm::vec3 spikeSize(.22f, .18f, .22f);
    constexpr glm::vec3 up(0.f, 1.f, 0.f);
    constexpr glm::vec3 faces[] = {up, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};

    Cone cone;
    cone.updateParams(1, spikeSides);
    const auto &spike = cone.generateShape();
    auto vertices = m_vertexData;
    vertices.reserve(vertices.size() + 5 * spikesPerSide * spikesPerSide * spike.size());

    for (glm::vec3 outward : faces) {
        const glm::vec3 tangent = outward == up ? glm::vec3(1.f, 0.f, 0.f) : glm::cross(up, outward);
        const glm::vec3 bitangent = glm::cross(tangent, outward);
        const glm::mat3 orientation(tangent, outward, bitangent);
        const glm::vec3 faceCenter = outward * (.495f + .5f * spikeSize.y);
        const float firstSpike = -.5f * (spikesPerSide - 1) * spikeSpacing;
        for (int row = 0; row < spikesPerSide; ++row) {
            for (int column = 0; column < spikesPerSide; ++column) {
                const glm::vec3 center = faceCenter + (firstSpike + column * spikeSpacing) * tangent
                                                   + (firstSpike + row * spikeSpacing) * bitangent;
                for (size_t i = 0; i < spike.size(); i += 6) {
                    const glm::vec3 position(spike[i], spike[i + 1], spike[i + 2]);
                    const glm::vec3 normal(spike[i + 3], spike[i + 4], spike[i + 5]);
                    const glm::vec3 vertex = center + orientation * (position * spikeSize);
                    const glm::vec3 vertexNormal = glm::normalize(orientation * (normal / spikeSize));
                    vertices.insert(vertices.end(), {vertex.x, vertex.y, vertex.z,
                                                     vertexNormal.x, vertexNormal.y, vertexNormal.z});
                }
            }
        }
    }
    return vertices;
}

void Cube::updateParams(int param1) {
    m_vertexData.clear();
    m_vertexData.reserve(36 * static_cast<size_t>(std::max(1, param1)) * std::max(1, param1) * 6);
    m_param1 = param1;
    setVertexData();
}

void Cube::makeTile(glm::vec3 topLeft,
                    glm::vec3 topRight,
                    glm::vec3 bottomLeft,
                    glm::vec3 bottomRight) {
    // Task 2: create a tile (i.e. 2 triangles) based on 4 given points.
    glm::vec3 normal = glm::normalize(glm::cross(bottomLeft - topLeft,
                                               topRight - topLeft));
    glm::vec3 vertices[] = {topLeft, bottomLeft, topRight,
                            topRight, bottomLeft, bottomRight};
    for (glm::vec3 vertex : vertices) {
        insertVec3(m_vertexData, vertex);
        insertVec3(m_vertexData, normal);
    }
}

void Cube::makeFace(glm::vec3 topLeft,
                    glm::vec3 topRight,
                    glm::vec3 bottomLeft,
                    glm::vec3 bottomRight) {
    // Task 3: create a single side of the cube out of the 4
    //         given points and makeTile()
    // Note: think about how param 1 affects the number of triangles on
    //       the face of the cube
    int subdivisions = m_param1 < 1 ? 1 : m_param1;
    glm::vec3 rightStep = (topRight - topLeft) / float(subdivisions);
    glm::vec3 downStep = (bottomLeft - topLeft) / float(subdivisions);
    for (int row = 0; row < subdivisions; ++row) {
        for (int col = 0; col < subdivisions; ++col) {
            glm::vec3 corner = topLeft + float(col) * rightStep + float(row) * downStep;
            makeTile(corner, corner + rightStep, corner + downStep,
                     corner + rightStep + downStep);
        }
    }


}

void Cube::setVertexData() {
    // Uncomment these lines for Task 2, then comment them out for Task 3:

    // makeTile(glm::vec3(-0.5f,  0.5f, 0.5f),
    //          glm::vec3( 0.5f,  0.5f, 0.5f),
    //          glm::vec3(-0.5f, -0.5f, 0.5f),
    //          glm::vec3( 0.5f, -0.5f, 0.5f));

    // Uncomment these lines for Task 3:

    makeFace(glm::vec3(-0.5f,  0.5f, 0.5f),
             glm::vec3( 0.5f,  0.5f, 0.5f),
             glm::vec3(-0.5f, -0.5f, 0.5f),
             glm::vec3( 0.5f, -0.5f, 0.5f));

    // Task 4: Use the makeFace() function to make all 6 sides of the cube
    makeFace(glm::vec3(0.5f, 0.5f, -0.5f), glm::vec3(-0.5f, 0.5f, -0.5f),
             glm::vec3(0.5f, -0.5f, -0.5f), glm::vec3(-0.5f, -0.5f, -0.5f));
    makeFace(glm::vec3(-0.5f, 0.5f, -0.5f), glm::vec3(-0.5f, 0.5f, 0.5f),
             glm::vec3(-0.5f, -0.5f, -0.5f), glm::vec3(-0.5f, -0.5f, 0.5f));
    makeFace(glm::vec3(0.5f, 0.5f, 0.5f), glm::vec3(0.5f, 0.5f, -0.5f),
             glm::vec3(0.5f, -0.5f, 0.5f), glm::vec3(0.5f, -0.5f, -0.5f));
    makeFace(glm::vec3(-0.5f, 0.5f, -0.5f), glm::vec3(0.5f, 0.5f, -0.5f),
             glm::vec3(-0.5f, 0.5f, 0.5f), glm::vec3(0.5f, 0.5f, 0.5f));
    makeFace(glm::vec3(-0.5f, -0.5f, 0.5f), glm::vec3(0.5f, -0.5f, 0.5f),
             glm::vec3(-0.5f, -0.5f, -0.5f), glm::vec3(0.5f, -0.5f, -0.5f));
}

// Inserts a glm::vec3 into a vector of floats.
// This will come in handy if you want to take advantage of vectors to build your shape!
void Cube::insertVec3(std::vector<float> &data, glm::vec3 v) {
    data.push_back(v.x);
    data.push_back(v.y);
    data.push_back(v.z);
}
