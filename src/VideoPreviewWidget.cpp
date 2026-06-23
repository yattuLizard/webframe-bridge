#include "framebridge/VideoPreviewWidget.h"

#include <QImage>
#include <QPainter>

#include <algorithm>

namespace framebridge {

VideoPreviewWidget::VideoPreviewWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(640, 360);
    setAutoFillBackground(false);
}

void VideoPreviewWidget::setFrame(const VideoFrame& frame)
{
    if (m_updatePending) {
        return;
    }

    const qsizetype expectedSize = static_cast<qsizetype>(std::max(0, frame.width))
        * static_cast<qsizetype>(std::max(0, frame.height))
        * 4;
    if (frame.width <= 0 || frame.height <= 0 || frame.rgba.size() < expectedSize) {
        clearFrame();
        return;
    }

    m_frame = frame;
    m_hasFrame = true;
    m_updatePending = true;
    update();
}

void VideoPreviewWidget::clearFrame()
{
    m_frame = VideoFrame {};
    m_hasFrame = false;
    m_updatePending = false;
    update();
}

void VideoPreviewWidget::paintGL()
{
    m_updatePending = false;

    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);

    if (!m_hasFrame) {
        return;
    }

    const QImage image(
        reinterpret_cast<const uchar*>(m_frame.rgba.constData()),
        m_frame.width,
        m_frame.height,
        m_frame.width * 4,
        QImage::Format_RGBA8888);
    painter.drawImage(targetRectForFrame(), image);
}

QRectF VideoPreviewWidget::targetRectForFrame() const
{
    if (!m_hasFrame || m_frame.width <= 0 || m_frame.height <= 0 || width() <= 0 || height() <= 0) {
        return QRectF();
    }

    const QSizeF widgetSize(width(), height());
    QSizeF frameSize(m_frame.width, m_frame.height);
    frameSize.scale(widgetSize, Qt::KeepAspectRatio);

    const QPointF topLeft(
        (widgetSize.width() - frameSize.width()) / 2.0,
        (widgetSize.height() - frameSize.height()) / 2.0);
    return QRectF(topLeft, frameSize);
}

} // namespace framebridge
