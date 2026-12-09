#pragma once

#include <GL/glew.h>

class HdrTarget {
public:
    void initialize();
    bool begin(int width, int height);
    void present(GLuint destination, bool toneMapping, float exposure, int outputWidth = 0, int outputHeight = 0,
                 bool bloom = false);
    void release();

private:
    bool resizeBloom();
    void drawBloom() const;
    void resolve() const;

    GLuint m_framebuffer = 0;
    GLuint m_color = 0;
    GLuint m_depth = 0;
    GLuint m_multisampleFramebuffer = 0;
    GLuint m_multisampleColor = 0;
    GLuint m_multisampleDepth = 0;
    int m_samples = 1;
    GLuint m_quad = 0;
    GLuint m_shader = 0;
    GLuint m_bloomFramebuffers[2] = {};
    GLuint m_bloomTextures[2] = {};
    GLuint m_extractShader = 0;
    GLuint m_blurShader = 0;
    GLint m_toneMappingLoc = -1;
    GLint m_exposureLoc = -1;
    GLint m_bloomEnabledLoc = -1;
    GLint m_blurDirectionLoc = -1;
    int m_width = 0;
    int m_height = 0;
    int m_bloomWidth = 0;
    int m_bloomHeight = 0;
};
