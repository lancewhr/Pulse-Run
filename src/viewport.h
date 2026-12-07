#pragma once
#include "particle_renderer.h"
#include "renderer.h"
#include "camera/camerapath.h"
#include "rendering/hdrtarget.h"
#include "simulation.h"
#include <GL/glew.h>
#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QString>
#include <QTimer>

class Viewport : public QOpenGLWidget {
    Q_OBJECT
  public:
    explicit Viewport(QWidget *parent = nullptr);
    ~Viewport() override;
    pulse::Simulation simulation;
    bool paused = false;
    bool toneMapping = true;
    float exposure = 1.2f, previewDuration = 9.f;
    bool previewing() const { return m_preview; }
    QString error;
    float fps = 0;
    void reset(pulse::Scenario scenario);
    void togglePause();
    void burst();
    void prepareCapture(pulse::Scenario scenario, float seconds);
    void finish();
    bool verifyMerge(const QString &directory);
    void advanceFrame(double elapsed);
    bool initialized() const { return m_initialized; }
  signals:
    void statsChanged();

  protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

  private:
    RenderData scene() const;
    void updateCamera();
    void advance();
    void hud();
    HdrTarget m_hdr;
    CameraPath m_path;
    bool m_preview = false;
    Renderer m_renderer;
    ParticleRenderer m_particles;
    Camera m_camera;
    pulse::FixedClock m_clock;
    QTimer m_timer;
    QElapsedTimer m_elapsed, m_fpsClock;
    int m_frameCount = 0;
    bool m_initialized = false, m_left = false, m_right = false;
};
