#include "hdrtarget.h"
#include "utils/shaderloader.h"

#include <algorithm>
#include <iostream>
#include <vector>

namespace {

void attachColorTexture(GLuint texture, int width, int height) {
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

}

void HdrTarget::initialize() {
    const char *vertex = ":/resources/shaders/display.vert";
    try {
        m_shader = ShaderLoader::createShaderProgram(vertex, ":/resources/shaders/display.frag");
        m_extractShader = ShaderLoader::createShaderProgram(vertex, ":/resources/shaders/bloom_extract.frag");
        m_blurShader = ShaderLoader::createShaderProgram(vertex, ":/resources/shaders/bloom_blur.frag");
    } catch (...) {
        release();
        throw;
    }
    m_toneMappingLoc = glGetUniformLocation(m_shader, "toneMapping");
    m_exposureLoc = glGetUniformLocation(m_shader, "exposure");
    m_bloomEnabledLoc = glGetUniformLocation(m_shader, "bloomEnabled");
    m_blurDirectionLoc = glGetUniformLocation(m_blurShader, "direction");
    glUseProgram(m_shader);
    glUniform1i(glGetUniformLocation(m_shader, "sceneColor"), 0);
    glUniform1i(glGetUniformLocation(m_shader, "bloomColor"), 1);
    glUseProgram(0);

    glGenVertexArrays(1, &m_quad);
    glGenFramebuffers(1, &m_framebuffer);
    glGenTextures(1, &m_color);
    glGenRenderbuffers(1, &m_depth);
    GLint maxSamples = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    m_samples = std::clamp(maxSamples, 1, 4);
    glGenFramebuffers(1, &m_multisampleFramebuffer);
    glGenRenderbuffers(1, &m_multisampleColor);
    glGenRenderbuffers(1, &m_multisampleDepth);
    glGenFramebuffers(2, m_bloomFramebuffers);
    glGenTextures(2, m_bloomTextures);
}

bool HdrTarget::begin(int width, int height) {
    if (width <= 0 || height <= 0 || !m_shader) {
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    if (width != m_width || height != m_height) {
        attachColorTexture(m_color, width, height);

        glBindRenderbuffer(GL_RENDERBUFFER, m_depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "HDR framebuffer is incomplete." << std::endl;
            m_width = m_height = 0;
            return false;
        }
        if (m_samples > 1) {
            glBindFramebuffer(GL_FRAMEBUFFER, m_multisampleFramebuffer);
            glBindRenderbuffer(GL_RENDERBUFFER, m_multisampleColor);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, m_samples, GL_RGBA16F, width, height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_multisampleColor);
            glBindRenderbuffer(GL_RENDERBUFFER, m_multisampleDepth);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, m_samples, GL_DEPTH_COMPONENT24, width, height);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_multisampleDepth);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                m_samples = 1;
                while (glGetError() != GL_NO_ERROR) {}
            }
        }
        m_width = width;
        m_height = height;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_samples > 1 ? m_multisampleFramebuffer : m_framebuffer);
    glEnable(GL_MULTISAMPLE);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return true;
}

void HdrTarget::resolve() const {
    if (m_samples <= 1) return;
    GLint readFramebuffer = 0, drawFramebuffer = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_multisampleFramebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_framebuffer);
    glBlitFramebuffer(0, 0, m_width, m_height, 0, 0, m_width, m_height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFramebuffer);
}

bool HdrTarget::resizeBloom() {
    const int width = std::max(1, m_width / 4);
    const int height = std::max(1, m_height / 4);
    if (width == m_bloomWidth && height == m_bloomHeight)
        return true;

    m_bloomWidth = m_bloomHeight = 0;
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFramebuffers[i]);
        attachColorTexture(m_bloomTextures[i], width, height);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return false;
    }
    m_bloomWidth = width;
    m_bloomHeight = height;
    return true;
}

void HdrTarget::drawBloom() const {
    glViewport(0, 0, m_bloomWidth, m_bloomHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFramebuffers[0]);
    glUseProgram(m_extractShader);
    glBindTexture(GL_TEXTURE_2D, m_color);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glUseProgram(m_blurShader);
    glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFramebuffers[1]);
    glBindTexture(GL_TEXTURE_2D, m_bloomTextures[0]);
    glUniform2f(m_blurDirectionLoc, 1.f, 0.f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindFramebuffer(GL_FRAMEBUFFER, m_bloomFramebuffers[0]);
    glBindTexture(GL_TEXTURE_2D, m_bloomTextures[1]);
    glUniform2f(m_blurDirectionLoc, 0.f, 1.f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void HdrTarget::present(GLuint destination, bool toneMapping, float exposure, int outputWidth, int outputHeight,
                        bool bloom) {
    resolve();
    const GLboolean framebufferSrgb = glIsEnabled(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_FRAMEBUFFER_SRGB); // The display shader does the encoding.
    glDisable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(m_quad);
    const bool bloomEnabled = bloom && resizeBloom();
    if (bloomEnabled) {
        drawBloom();
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, m_bloomTextures[0]);
        glActiveTexture(GL_TEXTURE0);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, destination);
    glViewport(0, 0, outputWidth > 0 ? outputWidth : m_width, outputHeight > 0 ? outputHeight : m_height);
    glUseProgram(m_shader);
    glUniform1i(m_toneMappingLoc, toneMapping);
    glUniform1f(m_exposureLoc, exposure);
    glUniform1i(m_bloomEnabledLoc, bloomEnabled);
    glBindTexture(GL_TEXTURE_2D, m_color);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (bloomEnabled) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }
    glUseProgram(0);
    glEnable(GL_DEPTH_TEST);
    if (framebufferSrgb) {
        glEnable(GL_FRAMEBUFFER_SRGB);
    }
}

// debug
glm::vec3 HdrTarget::readBrightestPixel() const {
    resolve();
    GLint readFramebuffer = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_framebuffer);
    std::vector<float> pixels(static_cast<size_t>(m_width) * m_height * 4);
    glReadPixels(0, 0, m_width, m_height, GL_RGBA, GL_FLOAT, pixels.data());
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer);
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
    glDeleteRenderbuffers(1, &m_multisampleColor);
    glDeleteRenderbuffers(1, &m_multisampleDepth);
    glDeleteFramebuffers(1, &m_multisampleFramebuffer);
    glDeleteTextures(1, &m_color);
    glDeleteFramebuffers(1, &m_framebuffer);
    glDeleteVertexArrays(1, &m_quad);
    glDeleteProgram(m_shader);
    glDeleteFramebuffers(2, m_bloomFramebuffers);
    glDeleteTextures(2, m_bloomTextures);
    glDeleteProgram(m_extractShader);
    glDeleteProgram(m_blurShader);
    *this = {};
}
