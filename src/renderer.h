#pragma once

#include <GL/glew.h>
#include <array>
#include "camera.h"
#include "utils/sceneparser.h"

namespace pulse { class ShatterSystem; }

class Renderer {
public:
    float distanceFade = 1.f;
    void initialize();
    void finish();
    void setScene(const RenderData &scene);
    void draw(const Camera &camera, int param1, int param2);
    void drawShatter(const Camera &camera, const pulse::ShatterSystem &system, glm::vec3 shellColor);

private:
    struct Mesh { GLuint vao = 0, vbo = 0; GLsizei count = 0; };
    struct Object {
        glm::mat4 model;
        glm::mat3 normal;
        glm::vec3 ambient, diffuse, specular, emissive;
        float shininess;
    };
    struct LightUniforms { GLint type, color, position, direction, intensity, angle, penumbra; };
    void updateMeshes(int param1, int param2);
    void uploadScene();
    GLuint m_shader = 0;
    static constexpr int spikedCubeIndex = 4;
    static constexpr int shardMeshIndex = spikedCubeIndex + 1;
    std::array<Mesh, shardMeshIndex + 1> m_meshes{};
    std::array<std::vector<Object>, spikedCubeIndex + 1> m_objects;
    std::vector<SceneLightData> m_lights;
    std::array<LightUniforms, 8> m_lightUniforms{};
    GLint m_model, m_normal, m_view, m_projection, m_camera, m_ambient, m_diffuse, m_specular, m_shininess, m_lightCount;
    GLint m_emissive;
    int m_param1 = -1, m_param2 = -1;
    bool m_sceneDirty = true;
};
