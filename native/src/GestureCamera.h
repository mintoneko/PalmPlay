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
    Q_PROPERTY(bool practice READ practice WRITE setPractice NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit GestureCamera(QMediaPlayer &player,QAudioOutput &audio,QObject *parent=nullptr);
    ~GestureCamera() override;
    int holdMs() const { return holdMs_; }
    void setHoldMs(int value);
    bool practice() const { return practice_; }
    void setPractice(bool on);
    bool active() const { return active_; }
    QString status() const { return status_; }
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void stop();
signals:
    void changed();
private:
    friend class SmokeCases;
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
    bool active_=false, busy_=false, permissionPending_=false, practice_=false;
    int holdMs_=550;
    int generation_=0;
    qint64 lastFrame_=-1000, seekAnchor_=0, ignorePosesThrough_=-1;
    float volumeAnchor_=0;
    GestureState motions_;
};
