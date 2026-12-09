#pragma once
#include "viewport.h"
#include <QComboBox>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QString>

class CourseEditor;

class Window : public QMainWindow {
  public:
    Window();
    Viewport *viewport() const { return m_view; }
    bool captureSuite(const QString &directory);
    bool recordSuite(const QString &directory);
    bool recordPresentation(const QString &directory, const QString &encoder);

  protected:
    void closeEvent(QCloseEvent *event) override;

  private:
    void updateStats();
    Viewport *m_view;
    QComboBox *m_scenario;
    QLabel *m_description, *m_stats;
    QPushButton *m_play;
    CourseEditor *m_editor = nullptr;
};
