#include "particle_renderer.h"
#include "utils/shaderloader.h"
#include <array>
#include <vector>

void ParticleRenderer::initialize() {
    m_shader = ShaderLoader::createShaderProgram(":/resources/shaders/particle.vert",
                                                 ":/resources/shaders/particle.frag");
    m_view = glGetUniformLocation(m_shader, "view");
    m_projection = glGetUniformLocation(m_shader, "projection");
    const float vertices[] = {-1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1};
    glGenVertexArrays(1, &m_vao);
    glBindVertexArray(m_vao);
    glGenBuffers(1, &m_quad);
    glBindBuffer(GL_ARRAY_BUFFER, m_quad);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glGenBuffers(1, &m_instances);
    glBindBuffer(GL_ARRAY_BUFFER, m_instances);
    for (int i = 1; i <= 4; ++i) {
        glEnableVertexAttribArray(i);
        const int sizes[] = {0, 3, 4, 1, 1}, offsets[] = {0, 0, 3, 7, 8};
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, 9 * sizeof(float),
                              reinterpret_cast<void *>(offsets[i] * sizeof(float)));
        glVertexAttribDivisor(i, 1);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void ParticleRenderer::finish() {
    glDeleteBuffers(1, &m_instances);
    glDeleteBuffers(1, &m_quad);
    glDeleteVertexArrays(1, &m_vao);
    glDeleteProgram(m_shader);
    m_instances = m_quad = m_vao = m_shader = 0;
}

void ParticleRenderer::draw(const Camera &camera, const pulse::ParticleSystem &system) {
    if (!m_shader || system.particles().empty())
        return;
    std::vector<std::array<float, 9>> data;
    data.reserve(system.particles().size());
    for (const auto &p : system.particles()) {
        const auto color = p.color();
        data.push_back({p.position.x, p.position.y, p.position.z, color.r, color.g, color.b,
                        color.a, p.size(), static_cast<float>(p.style)});
    }
    glUseProgram(m_shader);
    glUniformMatrix4fv(m_view, 1, GL_FALSE, &camera.view()[0][0]);
    glUniformMatrix4fv(m_projection, 1, GL_FALSE, &camera.projection()[0][0]);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_instances);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(data[0])),
                 data.data(), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(data.size()));
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}
