#include "context_cleanup.h"
#include <QOpenGLContext>
#include <QOpenGLWidget>

void connectContextCleanup(QOpenGLWidget *widget, const std::function<void()> &cleanup) {
    QObject::connect(widget->context(), &QOpenGLContext::aboutToBeDestroyed, widget, cleanup,
                     Qt::DirectConnection);
}
