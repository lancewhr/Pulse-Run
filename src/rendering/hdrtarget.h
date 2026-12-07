#pragma once

#include <GL/glew.h>
#include <glm/vec3.hpp>

class HdrTarget {
public:
    void initialize();
    bool begin(int width, int height);
    void present(GLuint destination, bool toneMapping, float exposure, int outputWidth = 0, int outputHeight = 0) const;
    glm::vec3 readBrightestPixel() const;
    void release();

private:
    GLuint m_framebuffer = 0;
    GLuint m_color = 0;
    GLuint m_depth = 0;
    GLuint m_quad = 0;
    GLuint m_shader = 0;
    GLint m_toneMappingLoc = -1;
    GLint m_exposureLoc = -1;
    int m_width = 0;
    int m_height = 0;
};
