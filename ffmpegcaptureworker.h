#ifndef CAPTURETHREAD_H
#define CAPTURETHREAD_H

#include "captureworkerinterface.h"

#include <QThread>
#include <QMutex>
#include <QImage>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libavdevice/avdevice.h>
}

class FfmpegCaptureWorker : public CaptureWorkerInterface
{
    Q_OBJECT
public:
    explicit FfmpegCaptureWorker(QObject *parent = nullptr);
    ~FfmpegCaptureWorker();

    void startCapturing() override;
    void stopCapturing() override;

    void setZoom(float zoom);
    void setTargetSize(int width, int height);

private:
    void cleanup();

private:
    bool m_running;
    QMutex m_mutex;

    AVFormatContext* m_formatContext;
    AVCodecContext* m_codecContext;
    SwsContext* m_swsContext;

    std::atomic<float> m_zoom;
    std::atomic<int> m_width;
    std::atomic<int> m_height;

    int m_lastCropW = 0;
    int m_lastCropH = 0;
};

#endif // CAPTURETHREAD_H
