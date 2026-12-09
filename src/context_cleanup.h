#pragma once
#include <functional>
#include <QObject>
class QOpenGLWidget;
QMetaObject::Connection connectContextCleanup(QOpenGLWidget *widget, const std::function<void()> &cleanup);
