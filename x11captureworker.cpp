#include "x11captureworker.h"

X11CaptureWorker::X11CaptureWorker(WId wid, int radius, QObject* parent)
    : CaptureWorkerInterface(parent), m_display(nullptr), m_windowId(wid), m_radius(radius), m_scratchPixmap(None), m_scratchPicture(None),
      m_shmImage(nullptr), m_shmInitialized(false) {}

X11CaptureWorker::~X11CaptureWorker() {
  stopCapturing();
  if (m_display) {
    XCloseDisplay(m_display);
  }
}

void X11CaptureWorker::stopCapturing() {
  QMutexLocker locker(&m_mutex);
  m_running = false;
}

void X11CaptureWorker::startCapturing() {
  if (!m_display) {
    XInitThreads();

    m_display = XOpenDisplay(nullptr);
    if (!m_display) {
      emit errorOccurred("Cannot open X display");
      return;
    }

    m_rootWindow = DefaultRootWindow(m_display);

    int eventBase, errorBase;

    if (!XCompositeQueryExtension(m_display, &eventBase, &errorBase)) {
      emit errorOccurred("XComposite extension not available");
      XCloseDisplay(m_display);
      m_display = nullptr;
      return;
    }

    if (!XShapeQueryExtension(m_display, &eventBase, &errorBase)) {
      emit errorOccurred("XShape extension not available, Window borders/transparency may be incorrect");
    }
  }

  while (m_running) {
    QPoint cursor;
    Window root, child;
    int rootX, rootY, winX, winY;
    unsigned int mask;

    if (XQueryPointer(m_display, m_rootWindow, &root, &child, &rootX, &rootY, &winX, &winY, &mask)) {
      cursor.setX(rootX);
      cursor.setY(rootY);

      QImage image = captureRegion(cursor);
      if (!image.isNull()) {
        emit frameCaptured(image);
      }
    }

    QThread::msleep(16);
  }
}

void X11CaptureWorker::setTargetSize(int width, int height) {
  m_width = width;
  m_height = height;
}

void X11CaptureWorker::setZoom(float zoom) {
  m_zoom = zoom;
}

QImage::Format X11CaptureWorker::getXImageFormat(XImage* image) {
  if (image->depth == 32 && image->bits_per_pixel == 32) {
    return QImage::Format_ARGB32;
  } else if (image->depth == 24 && image->bits_per_pixel == 32) {
    return QImage::Format_RGB32;
  } else if (image->depth == 16) {
    return QImage::Format_RGB16;
  }

  return QImage::Format_Invalid;
}

/*
QImage X11CaptureWorker::captureRegion(const QPoint& center) {
  int captureX = center.x() - m_radius;
  int captureY = center.y() - m_radius;

  int captureW = m_radius * 2;
  int captureH = m_radius * 2;

  if (captureX < 0) {
    captureX = 0;
  }

  if (captureY < 0) {
    captureY = 0;
  }

  XImage* desktopImage = XGetImage(m_display, m_rootWindow, captureX, captureY, captureW, captureH, AllPlanes, ZPixmap);

  if (!desktopImage) {
    emit errorOccurred("Could not grab root window image");
    return QImage();
  }

  QImage canvas = QImage((uchar*)desktopImage->data, captureW, captureH, getXImageFormat(desktopImage)).copy();
  XDestroyImage(desktopImage);

  if (canvas.isNull()) {
    emit errorOccurred("Failed to convert desktop XImage to QImage");
    return QImage();
  }

  QPainter painter(&canvas);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);

  Window root, parent;
  Window* children = nullptr;
  unsigned int nChildren = 0;

  if (XQueryTree(m_display, m_rootWindow, &root, &parent, &children, &nChildren) == 0) {
    painter.end();
    return canvas;
  }

  for (unsigned int i(0); i < nChildren; ++i) {
    Window win = children[i];

    XWindowAttributes attr;
    if (XGetWindowAttributes(m_display, win, &attr) == 0) {
      continue;
    }

    if (attr.map_state != IsViewable) {
      continue;
    }

    bool overlapsX = (attr.x + attr.width) > captureX && attr.x < (captureX + captureW);
    bool overlapsY = (attr.y + attr.height) > captureY && attr.y < (captureY + captureH);

    if (!overlapsX || !overlapsY) {
      continue;
    }

    if (win == m_windowId) {
      continue;
    }

    Pixmap windowPixmap = XCompositeNameWindowPixmap(m_display, win);

    if (windowPixmap == 0) {
      continue;
    }

    XImage* windowImage = XGetImage(m_display, windowPixmap, 0, 0, attr.width, attr.height, AllPlanes, ZPixmap);

    if (windowImage) {
      QImage windowContent = QImage((uchar*)windowImage->data, attr.width, attr.height, getXImageFormat(windowImage));

      int drawX = attr.x - captureX;
      int drawY = attr.y - captureY;

      if (!windowContent.isNull()) {
        painter.save();

        int nRects = 0;
        int ordering = 0;

        XRectangle* rects = XShapeGetRectangles(m_display, win, ShapeBounding, &nRects, &ordering);
        if (rects) {
          QRegion shapeRegion;

          for (int r(0); r < nRects; ++r) {
            shapeRegion += QRect(rects[r].x, rects[r].y, rects[r].width, rects[r].height);
          }
          XFree(rects);)

          shapeRegion.translate(drawX, drawY);

          painter.setClipRegion(shapeRegion);
        }

        painter.drawImage(drawX, drawY, windowContent);

        painter.restore();
      }

      XDestroyImage(windowImage);
    }

    XFreePixmap(m_display, windowPixmap);
  }

  if (children) {
    XFree(children);
  }

  painter.end();
  return canvas;
}
*/

void X11CaptureWorker::captureRegion(const QPoint& center) {
  int w = m_radius * 2;
  int h = m_radius * 2;
  int x = center.x() - m_radius;
  int y = center.y() - m_radius;

  /*
  if (!m_shmInitialized) {
    m_scratchPixmap = XCreatePixmap(m_display, m_rootWindow, w, h, 24);

    XRenderPictFormat* fmt = XRenderFindStandardFormat(m_display, PictStandardRGB24);
    XRenderPictureAttributes pa;
    pa.subwindow_mode = IncludeInferiors;
    m_scratchPicture = XRenderCreatePicture(m_display, m_scratchPixmap, fmt, CPSubwindowMode, &pa);

    m_shmImage = XShmCreateImage(m_display, DefaultVisual(m_display, 0), 24, ZPixmap, NULL, &m_shmInfo, w, h);
    m_shmInfo.shmid = shmget(IPC_PRIVATE, m_shmImage->bytes_per_line * m_shmImage->height, IPC_CREAT | 0777);
    m_shmInfo.shmaddr = m_shmImage->data = (char*)shmat(m_shmInfo.shmid, 0, 0);
    m_shmInfo.readOnly = false;

    XShmAttach(m_display, &m_shmInfo);
    XSync(m_display, False);
    shmctl(m_shmInfo.shmid, IPC_RMID, 0);

    m_shmInitialized = true;
  }
  */

  // Init
  if (!m_shmBuffer || m_shmBuffer->image()->width != w) {
    m_shmBuffer.reset(new XShmBuffer(m_display, w, h));

    if (!m_shmBuffer->isValid()) {
      return QImage();
    }

    if (m_scratchPicture) {
      XRenderFreePicture(m_display, m_scratchPicture);
    }

    if (m_scratchPixmap) {
      XFreePixmap(m_display, m_scratchPixmap);
    }

    m_scratchPixmap = XCreatePixmap(m_display, m_rootWindow, w, h, 24);

    XRenderPictFormat* fmt = XRenderFindStandardFormat(m_display, PictStandardRGB24);
    XRenderPictureAttributes pa;
    pa.subwindow_mode = IncludeInferiors;
    m_scratchPicture = XRenderCreatePicture(m_display, m_scratchPixmap, fmt, CPSubwindowMode, &pa);
  }

  // Create background (wallpaper)
  XRenderPictFormat* rootFmt = XRenderFindVisualFormat(m_display, DefaultVisual(m_display, 0));
  XRenderPictureAttributes pa;
  pa.subwindow_mode = IncludeInferiors;
  Picture rootPict = XRenderCreatePicture(m_display, m_rootWindow, rootFmt, CPSubwindowMode, &pa);

  XRenderComposite(m_display, PictOpSrc, rootPict, None, m_scratchPicture, x, y, 0, 0, 0, 0, w, h);
  XRenderFreePicture(m_display, rootPict);

  // Traverse the window tree
  Window rootWin, parent;
  Window* children = nullptr;
  unsigned int nChildren = 0;

  if (XQueryTree(m_display, m_rootWindow, &rootWin, &parent, &children, &nChildren)) {
    for (unsigned int i(0); i < nChildren; ++i) {
      Window win = children[i];

      if (win == m_windowId) {
        continue;
      }

      XWindowAttributes attr;
      if (!XGetWindowAttributes(m_display, win, &attr)) {
        continue;
      }

      if (attr.map_state != IsViewable) {
        continue;
      }

      if (attr.x + attr.width < x || attr.x > x + w || attr.y + attr.height < y || attr.y > y + h) {
        continue;
      }

      Pixmap winPixmap = XCompositeNameWindowPixmap(m_display, win);
      if (!winPixmap) {
        continue;
      }

      XRenderPictFormat* winFmt = XRenderFindVisualFormat(m_display, attr.visual);
      Picture winPict = XRenderCreatePicture(m_display, winPixmap, winFmt, 0, nullptr);

      int srcX = x - attr.x;
      int srcY = y - attr.y;

      XRenderComposite(m_display, PictOpOver, winPict, None, m_scratchPicture, srcX, srcY, 0, 0, 0, 0, w, h);

      XRenderFreePicture(m_display, winPict);
      XFreePixmap(m_display, winPixmap);
    }

    if (children) {
      XFree(children);
    }
  }

  // Fetch image
  XShmGetImage(m_display, m_scratchPixmap, m_shmBuffer->image(), 0, 0, AllPlanes);

  return m_shmBuffer->toQImage().copy();
}

void X11CaptureWorker::cleanupShm() {
  if (m_shmImage) {
    XShmDetach(m_display, &m_shmInfo);
    XDestroyImage(m_shmImage);
    shmdt(m_shmInfo.shmaddr);
    shmctl(m_shmInfo.shmid, IPC_RMID, 0);
    m_shmImage = nullptr;
  }

  if (m_scratchPicture) {
    XRenderFreePicture(m_display, m_scratchPicture);
  }
  if (m_scratchPixmap) {
    XFreePixmap(m_display, m_scratchPixmap);
  }

  m_scratchPicture = None;
  m_scratchPixmap = None;
  m_shmInitialized = false;
}
