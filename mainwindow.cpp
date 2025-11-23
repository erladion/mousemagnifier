#include "mainwindow.h"
#include "qapplication.h"

#include <QPainter>
#include <QScreen>
#include <QThread>

#ifdef Q_OS_WIN
#include <Windows.h>
#include "ffmpegcaptureworker.h"
#endif
#ifdef Q_OS_LINUX
#include <X11/Xlib.h>  // Include Xlib.h for Display and Window types
#include "x11captureworker.h"
#endif

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), m_zoomChanged(false), m_zoom(2.0), m_showCursor(false), m_zoomFontSize(24) {
  setMouseTracking(true);
  setWindowFlag(Qt::FramelessWindowHint);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setAttribute(Qt::WA_NoSystemBackground);

  resize(300, 300);

#ifdef Q_OS_WIN
  // Get the native handle (HWND) of the Qt window
  HWND hwnd = (HWND)winId();
  // Define the flag (Magic value 0x00000011 if header is old, or WDA_EXCLUDEFROMCAPTURE)
  // WDA_EXCLUDEFROMCAPTURE removes the window from capture but keeps it visible to user.
  unsigned long excludeFromCapture = 0x00000011;
  SetWindowDisplayAffinity(hwnd, excludeFromCapture);
#endif

  m_thread = new QThread();
#ifdef Q_OS_WIN
  m_worker = new FfmpegCaptureWorker();
#endif
#ifdef Q_OS_LINUX
  m_worker = new X11CaptureWorker(winId(), width());
#endif

  m_worker->moveToThread(m_thread);

  connect(m_thread, &QThread::started, m_worker, &CaptureWorkerInterface::startCapturing);
  connect(m_worker, &CaptureWorkerInterface::errorOccurred, this, &MainWindow::errorOccurred);
  connect(m_worker, &CaptureWorkerInterface::frameCaptured, this, &MainWindow::updateFrame);
  connect(m_worker, &CaptureWorkerInterface::finished, m_thread, &QThread::quit);
  connect(m_worker, &CaptureWorkerInterface::finished, m_worker, &QObject::deleteLater);
  connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);

  m_thread->start();

  // m_updateTimer.setSingleShot(true);
  m_updateTimer.setInterval(16);
  m_showZoom.setInterval(1000);

  // setWindowFlag(Qt::Tool);

  connect(&m_showZoom, &QTimer::timeout, this, [this] { m_zoomChanged = false; });
  connect(&m_updateTimer, &QTimer::timeout, this, &MainWindow::moveWindowToCursor);
  m_updateTimer.start();
}

MainWindow::~MainWindow() {}

void MainWindow::paintEvent(QPaintEvent* event) {
  QPainter painter(this);
  int w = width();
  int h = height();
  double zoom = m_zoom;

  if (!m_pixmap.isNull()) {
    painter.drawPixmap(rect(), m_pixmap, m_pixmap.rect());
  } else {
    qWarning() << "Pixmap is null!";
    painter.fillRect(rect(), Qt::black);
  }

  if (m_showCursor) {
    int cursorSize = 2;
    float zoomedCursorSize = zoom * cursorSize;
    QRectF cursorRect(rect().x() + (w / 2) - zoomedCursorSize / 2, rect().y() + (h / 2) - zoomedCursorSize / 2, zoomedCursorSize, zoom * cursorSize);
    painter.setPen(QPen(Qt::white, 1));
    painter.setCompositionMode(QPainter::RasterOp_SourceXorDestination);
    painter.drawRect(cursorRect);

    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
  }

  painter.setPen(QPen(Qt::black, 2));
  painter.drawRect(rect().adjusted(1, 1, -2, -2));
  if (m_zoomChanged) {
    painter.setPen(Qt::white);
    QFont f(font());
    f.setPointSize(m_zoomFontSize);
    f.setBold(true);
    painter.setFont(f);

    const QString zoomText = "x" + QString::number(zoom);
    const QRectF textRect(w - 100, 10, 90, 30);
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, zoomText);
  }
}

void MainWindow::showEvent(QShowEvent* event) {
  QScreen* screen = QApplication::primaryScreen();
  if (screen) {
    QRect screenRect = screen->geometry();
    const int x = screenRect.center().x() - width() / 2;
    const int y = screenRect.center().y() - height() / 2;

    move(x, y);
  }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
  if (m_worker) {
    m_worker->setTargetSize(width(), height());
  }

  QMainWindow::resizeEvent(event);
}

void MainWindow::zoomIn() {
  m_zoom += 0.5;
  if (m_worker) {
    m_worker->setZoom(m_zoom);
  }
}

void MainWindow::updateFrame(const QImage& image) {
  m_pixmap = QPixmap::fromImage(image);
  update();
}

void MainWindow::errorOccurred(const QString& error) {
  qWarning() << error;
}

void MainWindow::moveWindowToCursor() {
  QPoint pos = QCursor::pos();
  QScreen* screen = QApplication::primaryScreen();
  QRect screenGeo = screen->geometry();

  float zoom = m_zoom;

  int captureW = qRound(width() / zoom);
  int captureRadius = captureW / 2;

  int minOffset = captureRadius + 10;

  int x = pos.x() + minOffset;
  int y = pos.y() + minOffset;

  if (x + width() > screenGeo.right()) {
    x = pos.x() - captureRadius - width() - 10;
  }

  if (y + height() > screenGeo.bottom()) {
    y = pos.y() - captureRadius - height() - 10;
  }

  if (x < screenGeo.left()) {
    x = screenGeo.left();
  }

  if (y < screenGeo.top()) {
    y = screenGeo.top();
  }

  move(x, y);
}

/*
 * void MainWindow::moveWindowToCursor() {
  QPoint pos = QCursor::pos();
  QScreen* screen = QApplication::primaryScreen();
  qreal dpr = screen ? screen->devicePixelRatio() : 1.0;
  QRect screenGeo = screen->geometry();

  int captureW = qRound((width() * dpr) / m_zoom);
  int captureRadius = captureW / 2;

  int padding = 30;

  int offset = qRound((captureRadius + padding) / dpr);

  int x = pos.x() + offset;
  int y = pos.y() + offset;

  if (x + width() > screenGeo.right()) {
    x = pos.x() - offset - width();
  }

  if (y + height() > screenGeo.bottom()) {
    y = pos.y() - offset - height();
  }

  if (x < screenGeo.left()) {
    x = screenGeo.left();
  }

  if (y < screenGeo.top()) {
    y = screenGeo.top();
  }

  move(x, y);
}*/
