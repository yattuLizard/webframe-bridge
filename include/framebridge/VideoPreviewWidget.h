#pragma once

#include "framebridge/OutputTypes.h"

#include <QOpenGLWidget>

namespace framebridge {

class VideoPreviewWidget final : public QOpenGLWidget {
    Q_OBJECT

public:
    explicit VideoPreviewWidget(QWidget* parent = nullptr);

public slots:
    void setFrame(const VideoFrame& frame);
    void clearFrame();

protected:
    void paintGL() override;

private:
    QRectF targetRectForFrame() const;

    VideoFrame m_frame;
    bool m_hasFrame = false;
    bool m_updatePending = false;
};

} // namespace framebridge
