#pragma once
#include "HandModel.h"
#include <QCamera>
#include <QElapsedTimer>
#include <QMediaCaptureSession>
#include <QMediaPlayer>
#include <QThread>
#include <QVideoSink>
#include <memory>

class GestureCamera final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int holdMs READ holdMs WRITE setHoldMs NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit GestureCamera(QMediaPlayer &player,QAudioOutput &audio,QObject *parent=nullptr);
    ~GestureCamera() override;
    int holdMs() const { return holdMs_; }
    void setHoldMs(int value);
    bool active() const { return active_; }
    QString status() const { return status_; }
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void stop();
signals:
    void changed();
private:
    void start();
    void message(const QString&);
    void consume(const QVideoFrame&);
    void apply(const std::optional<Pose>&,qint64);
    QMediaPlayer &player_;
    QAudioOutput &audio_;
    QMediaCaptureSession session_;
    QVideoSink sink_;
    std::unique_ptr<QCamera> camera_;
    QElapsedTimer clock_;
    QThread workerThread_;
    QObject *worker_=nullptr;
    // Accessed exclusively inside the worker thread, including destruction.
    std::unique_ptr<HandModel> model_;
    QString status_=QStringLiteral("手势关闭");
    bool active_=false,busy_=false,latched_=false,permissionPending_=false;
    int holdMs_=550;
    int generation_=0,axis_=0,missing_=0;
    qint64 lastFrame_=-1000,lastResult_=-1000,palmStart_=-1,lastToggle_=-2000,pinchStart_=-1,seekAnchor_=0;
    bool dragging_=false;
    float x0_=0,y0_=0,x_=0,y_=0,volumeAnchor_=0;
};
