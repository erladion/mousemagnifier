#ifndef X11CAPTUREWORKER_H
#define X11CAPTUREWORKER_H

#include "captureworkerinterface.h"

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPainter>
#include <QScreen>
#include <QThread>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xrender.h>
#include <X11/extensions/shape.h>

#include <X11/extensions/XShm.h>
#include <X11/extensions/Xrender.h>

#include "xshmbuffer.h"

class X11CaptureWorker : public CaptureWorkerInterface {
  Q_OBJECT

public:
  X11CaptureWorker(WId wid, int radius, QObject* parent = nullptr);

  ~X11CaptureWorker();

  void stopCapturing() override;
  void startCapturing() override;

  void setTargetSize(int width, int height) override;
  void setZoom(float zoom) override;

private:
  QImage::Format getXImageFormat(XImage* image);
  QImage captureRegion(const QPoint& center);

  void cleanupShm();

private:
  QMutex m_mutex;
  Display* m_display;
  WId m_rootWindow;
  const WId m_windowId;
  const int m_radius;
  bool m_running;
  int m_width;
  int m_height;
  float m_zoom;

  Pixmap m_scratchPixmap;
  Picture m_scratchPicture;

  QScopedPointer<XShmBuffer> m_shmBuffer;
};

#endif  // X11CAPTUREWORKER_H
