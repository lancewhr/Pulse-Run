#pragma once
#include <functional>
class QOpenGLWidget;
void connectContextCleanup(QOpenGLWidget *widget, const std::function<void()> &cleanup);
