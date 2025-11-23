#include "ffmpegcaptureworker.h"
#include "qscreen.h"

#include <QApplication>
#include <QDebug>
#include <QImage>

FfmpegCaptureWorker::FfmpegCaptureWorker(QObject* parent)
    : CaptureWorkerInterface{parent},

      m_formatContext(nullptr), m_codecContext(nullptr), m_swsContext(nullptr), m_running(false), m_zoom(2.0f), m_width(300), m_height(300) {
  avdevice_register_all();
  avformat_network_init();
}

FfmpegCaptureWorker::~FfmpegCaptureWorker() {
  stopCapturing();
  cleanup();
}

void FfmpegCaptureWorker::stopCapturing() {
  QMutexLocker locker(&m_mutex);
  m_running = false;
}

void FfmpegCaptureWorker::cleanup() {
  if (m_swsContext) {
    sws_freeContext(m_swsContext);
  };
  if (m_codecContext) {
    avcodec_free_context(&m_codecContext);
  };
  if (m_formatContext) {
    avformat_close_input(&m_formatContext);
  };
  m_swsContext = nullptr;
  m_codecContext = nullptr;
  m_formatContext = nullptr;
}

void FfmpegCaptureWorker::startCapturing() {
  qWarning() << __FUNCTION__;
  m_running = true;

  // --- 1. FIND INPUT FORMAT (Platform Specific) ---
  const AVInputFormat* inputFmt = nullptr;
  const char* deviceName = nullptr;
  AVDictionary* options = nullptr;

#ifdef Q_OS_WIN
  inputFmt = av_find_input_format("gdigrab");
  deviceName = "desktop";
  // Optional: Disable drawing the mouse cursor for speed
  // av_dict_set(&options, "draw_mouse", "0", 0);
#elif defined(Q_OS_LINUX)
  inputFmt = av_find_input_format("x11grab");
  deviceName = ":0.0";
#endif

  if (!inputFmt) {
    emit errorOccurred("Could not find platform input format (gdigrab/x11grab).");
    return;
  }

  // --- 2. OPEN INPUT DEVICE ---
  if (avformat_open_input(&m_formatContext, deviceName, inputFmt, &options) != 0) {
    emit errorOccurred("Could not open input device.");
    return;
  }

  // --- 3. FIND VIDEO STREAM ---
  if (avformat_find_stream_info(m_formatContext, nullptr) < 0) {
    emit errorOccurred("Could not find stream info.");
    cleanup();
    return;
  }

  int videoStreamIdx = -1;
  for (unsigned int i = 0; i < m_formatContext->nb_streams; i++) {
    if (m_formatContext->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
      videoStreamIdx = i;
      break;
    }
  }

  if (videoStreamIdx == -1) {
    emit errorOccurred("No video stream found.");
    cleanup();
    return;
  }

  // --- 4. PREPARE DECODER ---
  AVCodecParameters* codecParams = m_formatContext->streams[videoStreamIdx]->codecpar;
  const AVCodec* codec = avcodec_find_decoder(codecParams->codec_id);

  m_codecContext = avcodec_alloc_context3(codec);
  avcodec_parameters_to_context(m_codecContext, codecParams);

  if (avcodec_open2(m_codecContext, codec, nullptr) < 0) {
    emit errorOccurred("Could not open codec.");
    cleanup();
    return;
  }

  // --- 5. PREPARE FRAMES & SCALER ---
  AVPacket* packet = av_packet_alloc();
  AVFrame* frame = av_frame_alloc();

  // Initialize SwsContext later, once we know the frame size

  // --- 6. CAPTURE LOOP ---
  while (m_running) {
    if (av_read_frame(m_formatContext, packet) >= 0) {
      if (packet->stream_index == videoStreamIdx) {
        if (avcodec_send_packet(m_codecContext, packet) == 0) {        // Send packet to decoder
          while (avcodec_receive_frame(m_codecContext, frame) == 0) {  // Receive decoded frame
            QPoint position = QCursor::pos();
            QScreen* screen = QApplication::primaryScreen();
            qreal dpr = screen ? screen->devicePixelRatio() : 1.0;

            int physMouseX = position.x() * dpr;
            int physMouseY = position.y() * dpr;

            float zoom = m_zoom.load();
            int width = m_width.load();
            int height = m_height.load();

            int cropW = width / zoom;
            int cropH = height / zoom;

            int cropX = physMouseX - (cropW / 2);
            int cropY = physMouseY - (cropH / 2);

            if (cropX < 0) {
              cropX = 0;
            }
            if (cropY < 0) {
              cropY = 0;
            }

            if (cropX + cropW > m_codecContext->width) {
              cropX = m_codecContext->width - cropW;
            }

            if (cropY + cropH > m_codecContext->height) {
              cropY = m_codecContext->height - cropH;
            }

            cropX &= ~1;
            cropY &= ~1;

            // Initialize Scaler once
            if (!m_swsContext || cropW != m_lastCropW || cropH != m_lastCropH) {
              if (m_swsContext) {
                sws_freeContext(m_swsContext);
              }

              m_swsContext =
                  sws_getContext(cropW, cropH, m_codecContext->pix_fmt, cropW, cropH, AV_PIX_FMT_RGB32, SWS_POINT, nullptr, nullptr, nullptr);

              m_lastCropW = cropW;
              m_lastCropH = cropH;
            }

            const uint8_t* srcData[4];
            int srcLineSize[4];

            for (int i(0); i < 4; ++i) {
              srcLineSize[i] = frame->linesize[i];
            }

            const AVPixFmtDescriptor* desc = av_pix_fmt_desc_get(m_codecContext->pix_fmt);

            if (desc && (desc->flags & AV_PIX_FMT_FLAG_PLANAR)) {
              srcData[0] = frame->data[0] + cropY * frame->linesize[0] + cropX;
              srcData[1] = frame->data[1] + (cropY / 2) * frame->linesize[1] + (cropX / 2);
              srcData[2] = frame->data[2] + (cropY / 2) * frame->linesize[2] + (cropX / 2);
            } else {
              int bpp = av_get_bits_per_pixel(desc) / 8;

              srcData[0] = frame->data[0] + (cropY * frame->linesize[0]) + (cropX * bpp);
              srcData[1] = nullptr;
              srcData[2] = nullptr;
            }

            // Prepare QImage
            QImage img(cropW, cropH, QImage::Format_RGB32);

            // Setup destination pointers (write directly to QImage bits)
            uint8_t* dest[4] = {img.bits(), nullptr, nullptr, nullptr};
            int destLinesize[4] = {static_cast<int>(img.bytesPerLine()), 0, 0, 0};

            // Convert YUV -> RGB
            sws_scale(m_swsContext, srcData, srcLineSize, 0, cropH, dest, destLinesize);

            // Send to GUI
            qWarning() << "Sending image to gui";
            emit frameCaptured(img);
          }
        }
      }
      av_packet_unref(packet);
    }

    // Process UI events (check if m_running changed)
    QApplication::processEvents();
  }

  // Cleanup
  av_packet_free(&packet);
  av_frame_free(&frame);
  cleanup();
}

void FfmpegCaptureWorker::setZoom(float zoom) {
  m_zoom = zoom;
}

void FfmpegCaptureWorker::setTargetSize(int width, int height){
  m_width = width;
  m_height = height;
}
