#include "hdrtarget.h"
#include "utils/shaderloader.h"

#include <algorithm>
#include <iostream>
#include <vector>

void HdrTarget::initialize() {
    m_shader = ShaderLoader::createShaderProgram(":/resources/shaders/display.vert",
                                                 ":/resources/shaders/display.frag");
    m_toneMappingLoc = glGetUniformLocation(m_shader, "toneMapping");
    m_exposureLoc = glGetUniformLocation(m_shader, "exposure");
    glUseProgram(m_shader);
    glUniform1i(glGetUniformLocation(m_shader, "sceneColor"), 0);
    glUseProgram(0);

    glGenVertexArrays(1, &m_quad);
    glGenFramebuffers(1, &m_framebuffer);
    glGenTextures(1, &m_color);
    glGenRenderbuffers(1, &m_depth);
}

bool HdrTarget::begin(int width, int height) {
    if (width <= 0 || height <= 0 || !m_shader) {
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    if (width != m_width || height != m_height) {
        glBindTexture(GL_TEXTURE_2D, m_color);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_color, 0);
        glBindTexture(GL_TEXTURE_2D, 0);

        glBindRenderbuffer(GL_RENDERBUFFER, m_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "HDR framebuffer is incomplete." << std::endl;
            m_width = m_height = 0;
            return false;
        }
        m_width = width;
        m_height = height;
    }

    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return true;
}

void HdrTarget::present(GLuint destination, bool toneMapping, float exposure, int outputWidth, int outputHeight) const {
    glBindFramebuffer(GL_FRAMEBUFFER, destination);
    glViewport(0, 0, outputWidth > 0 ? outputWidth : m_width, outputHeight > 0 ? outputHeight : m_height);
    const GLboolean framebufferSrgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_FRAMEBUFFER_SRGB); // The display shader does the encoding.
    glDisable(GL_DEPTH_TEST);
    glUseProgram(m_shader);
    glUniform1i(m_toneMappingLoc, toneMapping);
    glUniform1f(m_exposureLoc, exposure);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_color);
    glBindVertexArray(m_quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glEnable(GL_DEPTH_TEST);
    if (framebufferSrgb) {
        glEnable(GL_FRAMEBUFFER_SRGB);
    }
}

// debug
glm::vec3 HdrTarget::readBrightestPixel() const {
    std::vector<float> pixels(static_cast<size_t>(m_width) * m_height * 4);
    glReadPixels(0, 0, m_width, m_height, GL_RGBA, GL_FLOAT, pixels.data());
    glm::vec3 brightest(0.f);
    float peak = 0.f;
    for (size_t i = 0; i < pixels.size(); i += 4) {
        const float channel = std::max({pixels[i], pixels[i + 1], pixels[i + 2]});
        if (channel > peak) {
            brightest = {pixels[i], pixels[i + 1], pixels[i + 2]};
            peak = channel;
        }
    }
    return brightest;
}

void HdrTarget::release() {
    glDeleteRenderbuffers(1, &m_depth);
    glDeleteTextures(1, &m_color);
    glDeleteFramebuffers(1, &m_framebuffer);
    glDeleteVertexArrays(1, &m_quad);
    glDeleteProgram(m_shader);
    *this = {};
}
