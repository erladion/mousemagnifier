#ifndef XSHMBUFFER_H
#define XSHMBUFFER_H

#include <X11/Xlib.h>
#include <X11/extensions/XShm.h>

#include <sys/ipc.h>
#include <sys/shm.h>

#include <QDebug>
#include <QImage>

class XShmBuffer {
public:
  XShmBuffer(Display* display, int width, int height, int depth = 24) : m_display(display), m_image(nullptr), m_valid(false) {
    m_image = XShmCreateImage(m_display, DefaultVisual(m_display, 0), depth, ZPixmap, nullptr, &m_shmInfo, width, height);

    if (!m_image) {
      return;
    }

    size_t size = m_image->bytes_per_line * m_image->height;
    m_shmInfo.shmid = shmget(IPC_PRIVATE, size, IPC_CREAT | 0777);

    if (m_shmInfo.shmid < 0) {
      qWarning() << "Failed to allocate shared memory segment";
      XDestroyImage(m_image);
      m_image = nullptr;
      return;
    }

    m_shmInfo.shmaddr = m_image->data = (char*)shmat(m_shmInfo.shmid, 0, 0);
    m_shmInfo.readOnly = False;

    if (m_shmInfo.shmaddr == (char*)-1) {
      qWarning() << "Failed to attach memory to process";
      XDestroyImage(m_image);
      m_image = nullptr;
      return;
    }

    if (!XShmAttach(m_display, &m_shmInfo)) {
      qWarning() << "X Server failed to attach";
      return;
    }

    XSync(m_display, False);

    shmctl(m_shmInfo.shmid, IPC_RMID, 0);
    m_valid = true;
  }

  ~XShmBuffer() {
    if (m_image) {
      if (m_valid) {
        XShmDetach(m_display, &m_shmInfo);
      }
      XDestroyImage(m_image);
    }
  }

  bool isValid() const { return m_valid; }

  XImage* image() const { return m_image; }

  Pixmap pixmap() const { return None; }

  QImage toQImage() const {
    if (!m_valid || !m_image) {
      return QImage();
    }

    return QImage((uchar*)m_image->data, m_image->width, m_image->height, m_image->bytes_per_line, QImage::Format_RGB32);
  }

private:
  Display* m_display;
  XShmSegmentInfo m_shmInfo;
  XImage* m_image;
  bool m_valid;
};

#endif  // XSHMBUFFER_H
