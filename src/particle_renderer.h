#pragma once
#include "camera.h"
#include "particles.h"
#include <GL/glew.h>

class ParticleRenderer {
  public:
    void initialize();
    void finish();
    void draw(const Camera &camera, const pulse::ParticleSystem &system);

  private:
    GLuint m_shader = 0, m_vao = 0, m_quad = 0, m_instances = 0;
    GLint m_view = -1, m_projection = -1;
};
