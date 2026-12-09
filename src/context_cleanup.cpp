#include "context_cleanup.h"
#include <QOpenGLContext>
#include <QOpenGLWidget>

QMetaObject::Connection connectContextCleanup(QOpenGLWidget *widget, const std::function<void()> &cleanup) {
    return QObject::connect(widget->context(), &QOpenGLContext::aboutToBeDestroyed, widget, cleanup,
                     Qt::DirectConnection);
}
