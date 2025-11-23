#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QElapsedTimer>
#include <QMainWindow>
#include <QThread>
#include <QTimer>

#include "captureworkerinterface.h"

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  MainWindow(QWidget* parent = nullptr);
  ~MainWindow();

  void paintEvent(QPaintEvent* event) override;
  void showEvent(QShowEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

  void zoomIn();

  void updateFrame(const QImage& image);
  void errorOccurred(const QString& error);

private:
  void moveWindowToCursor();

private:
  QWidget* m_grabBuffer;
  QTimer m_showZoom;
  QTimer m_updateTimer;

  bool m_zoomChanged;
  double m_zoom;

  QPixmap m_overlayPixmap;
  QPixmap m_pixmap;

  bool m_showCursor;
  double m_zoomFontSize;

  QElapsedTimer m_grabTimer;

  QThread* m_thread;
  CaptureWorkerInterface* m_worker;
};
#endif  // MAINWINDOW_H
