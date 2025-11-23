#ifndef CAPTUREWORKERINTERFACE_H
#define CAPTUREWORKERINTERFACE_H

#include <QObject>

class CaptureWorkerInterface : public QObject {
  Q_OBJECT
public:
  CaptureWorkerInterface(QObject* parent = nullptr) : QObject(parent) {}
  virtual void stopCapturing() = 0;
  virtual void startCapturing() = 0;

  virtual void setTargetSize(int width, int height) = 0;
  virtual void setZoom(float zoom) = 0;

signals:
  void frameCaptured(const QImage& image);
  void errorOccurred(const QString& error);
  void finished();
};

#endif  // CAPTUREWORKERINTERFACE_H
