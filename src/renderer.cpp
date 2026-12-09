#include "renderer.h"
#include "utils/graphicsmath.h"
#include "utils/shaderloader.h"
#include "shapes/Cube.h"
#include "shapes/Cone.h"
#include "shapes/Cylinder.h"
#include "shapes/Sphere.h"
#include "shatter.h"
#include <algorithm>

void Renderer::initialize() {
    m_shader = ShaderLoader::createShaderProgram(":/resources/shaders/default.vert", ":/resources/shaders/default.frag");
    auto uniform = [this](const char *name) { return glGetUniformLocation(m_shader, name); };
    m_model = uniform("model"); m_normal = uniform("normalMatrix");
    m_view = uniform("view"); m_projection = uniform("projection");
    m_camera = uniform("cameraPosition"); m_ambient = uniform("ambientColor");
    m_diffuse = uniform("diffuseColor"); m_specular = uniform("specularColor");
    m_emissive = uniform("emissiveColor");
    m_shininess = uniform("shininess"); m_lightCount = uniform("lightCount");
    for (int i = 0; i < 8; ++i) {
        auto location = [&](const char *field) { return uniform(("lights[" + std::to_string(i) + "]." + field).c_str()); };
        m_lightUniforms[i] = {location("type"), location("color"), location("position"), location("direction"), location("intensity"), location("angle"), location("penumbra")};
    }
    for (auto &mesh : m_meshes) {
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void *>(3 * sizeof(float)));
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_sceneDirty = true;
}

void Renderer::finish() {
    for (auto &mesh : m_meshes) {
        glDeleteVertexArrays(1, &mesh.vao);
        glDeleteBuffers(1, &mesh.vbo);
        mesh = {};
    }
    glDeleteProgram(m_shader);
    m_shader = 0;
    m_param1 = m_param2 = -1;
}

void Renderer::setScene(const RenderData &scene) {
    m_lights = scene.lights;
    for (auto &objects : m_objects) objects.clear();
    for (const auto &shape : scene.shapes) {
        const auto primitive = shape.primitive.type;
        const int index = static_cast<int>(primitive);
        if (primitive != PrimitiveType::PRIMITIVE_SPIKED_CUBE && (index < 0 || index >= spikedCubeIndex))
            continue;
        const int type = primitive == PrimitiveType::PRIMITIVE_SPIKED_CUBE ? spikedCubeIndex : index;
        const auto &material = shape.primitive.material;
        m_objects[type].push_back({shape.ctm, glm::transpose(glm::inverse(glm::mat3(shape.ctm))),
            scene.globalData.ka * glm::vec3(material.cAmbient),
            scene.globalData.kd * glm::vec3(material.cDiffuse),
            scene.globalData.ks * glm::vec3(material.cSpecular), glm::vec3(material.cEmissive), material.shininess});
    }
    m_sceneDirty = true;
}

void Renderer::updateMeshes(int param1, int param2) {
    param1 = std::max(1, param1);
    param2 = std::max(3, param2);
    if (m_param1 == param1 && m_param2 == param2) return;
    auto upload = [&](int index, const std::vector<float> &data) {
        glBindBuffer(GL_ARRAY_BUFFER, m_meshes[index].vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
        m_meshes[index].count = static_cast<GLsizei>(data.size() / 6);
    };
    if (m_param1 != param1) {
        Cube cube;
        cube.updateParams(1);
        upload(0, cube.generateShape());
        upload(spikedCubeIndex, cube.generateSpikedShape());
    }
    Cone cone; cone.updateParams(param1, param2); upload(1, cone.generateShape());
    Cylinder cylinder; cylinder.updateParams(param1, param2); upload(2, cylinder.generateShape());
    Sphere sphere; sphere.updateParams(std::max(32, param1), std::max(64, param2)); upload(3, sphere.generateShape());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_param1 = param1; m_param2 = param2;
}

void Renderer::uploadScene() {
    const int count = static_cast<int>(std::min<size_t>(m_lights.size(), 8));
    glUniform1i(m_lightCount, count);
    for (int i = 0; i < count; ++i) {
        const auto &light = m_lights[i];
        const auto &u = m_lightUniforms[i];
        glUniform1i(u.type, static_cast<int>(light.type));
        glUniform3fv(u.color, 1, &light.color[0]);
        glUniform3fv(u.position, 1, &light.pos[0]);
        glm::vec3 direction(light.dir);
        if (glm::dot(direction, direction) > 0.f) direction = glm::normalize(direction);
        glUniform3fv(u.direction, 1, &direction[0]);
        glUniform1f(u.intensity, light.intensity);
        glUniform1f(u.angle, light.angle);
        glUniform1f(u.penumbra, light.penumbra);
    }
    m_sceneDirty = false;
}

void Renderer::draw(const Camera &camera, int param1, int param2) {
    if (!m_shader) return;
    updateMeshes(param1, param2);
    glUseProgram(m_shader);
    glUniform1f(glGetUniformLocation(m_shader, "distanceFade"), distanceFade);
    if (m_sceneDirty) uploadScene();
    glUniform3f(glGetUniformLocation(m_shader, "globalCoefficients"), 1, 1, 1);
    glUniform1f(glGetUniformLocation(m_shader, "lightScale"), 1);
    glUniformMatrix4fv(m_view, 1, GL_FALSE, &camera.view()[0][0]);
    glUniformMatrix4fv(m_projection, 1, GL_FALSE, &camera.projection()[0][0]);
    glm::vec3 position = camera.position();
    glUniform3fv(m_camera, 1, &position[0]);
    const Object *lastMaterial = nullptr;
    for (size_t type = 0; type < m_objects.size(); ++type) {
        if (m_objects[type].empty()) continue;
        glBindVertexArray(m_meshes[type].vao);
        for (const auto &object : m_objects[type]) {
            glUniformMatrix4fv(m_model, 1, GL_FALSE, &object.model[0][0]);
            glUniformMatrix3fv(m_normal, 1, GL_FALSE, &object.normal[0][0]);
            if (!lastMaterial || object.ambient != lastMaterial->ambient
                || object.diffuse != lastMaterial->diffuse
                || object.specular != lastMaterial->specular
                || object.emissive != lastMaterial->emissive
                || object.shininess != lastMaterial->shininess) {
                glUniform3fv(m_ambient, 1, &object.ambient[0]);
                glUniform3fv(m_diffuse, 1, &object.diffuse[0]);
                glUniform3fv(m_specular, 1, &object.specular[0]);
                glUniform3fv(m_emissive, 1, &object.emissive[0]);
                glUniform1f(m_shininess, object.shininess);
                lastMaterial = &object;
            }
            glDrawArrays(GL_TRIANGLES, 0, m_meshes[type].count);
        }
    }
    glBindVertexArray(0);
    glUseProgram(0);
}

void Renderer::drawShatter(const Camera &camera, const pulse::ShatterSystem &system,
                            glm::vec3 shellColor) {
    if (!m_shader || system.shards().empty()) return;
    std::vector<float> vertices;
    for (bool interior : {false, true}) {
        for (const auto &shard : system.shards()) {
            const glm::mat3 rotation = glm::mat3_cast(shard.orientation);
            for (const auto &vertex : interior ? shard.interior : shard.shell) {
                const auto position = shard.position + rotation * vertex.position;
                const auto normal = rotation * vertex.normal;
                vertices.insert(vertices.end(), {position.x, position.y, position.z,
                                                  normal.x, normal.y, normal.z});
            }
        }
    }
    GLsizei shellCount = 0;
    for (const auto &shard : system.shards())
        shellCount += static_cast<GLsizei>(shard.shell.size());
    const auto totalCount = static_cast<GLsizei>(vertices.size() / 6);
    auto &mesh = m_meshes[shardMeshIndex];
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STREAM_DRAW);
    glUseProgram(m_shader);
    if (m_sceneDirty) uploadScene();
    const glm::mat4 model(1);
    const glm::mat3 normal(1);
    glUniformMatrix4fv(m_model, 1, GL_FALSE, &model[0][0]);
    glUniformMatrix3fv(m_normal, 1, GL_FALSE, &normal[0][0]);
    glUniformMatrix4fv(m_view, 1, GL_FALSE, &camera.view()[0][0]);
    glUniformMatrix4fv(m_projection, 1, GL_FALSE, &camera.projection()[0][0]);
    const auto cameraPosition = camera.position();
    glUniform3fv(m_camera, 1, &cameraPosition[0]);
    glUniform1f(m_shininess, 28.f);
    const glm::vec3 specular(.15f);
    glUniform3fv(m_specular, 1, &specular[0]);
    for (bool interior : {false, true}) {
        const glm::vec3 color = interior ? GraphicsMath::mix(shellColor, glm::vec3(.7f, .1f, .8f), .65f) : shellColor;
        const glm::vec3 ambient = color * .28f;
        const glm::vec3 diffuse = color * .8f;
        const glm::vec3 emissive = color * (interior ? .16f : .035f);
        glUniform3fv(m_ambient, 1, &ambient[0]);
        glUniform3fv(m_diffuse, 1, &diffuse[0]);
        glUniform3fv(m_emissive, 1, &emissive[0]);
        glDrawArrays(GL_TRIANGLES, interior ? shellCount : 0,
                     interior ? totalCount - shellCount : shellCount);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}
