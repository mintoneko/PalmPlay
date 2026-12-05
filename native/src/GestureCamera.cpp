#include "GestureCamera.h"
#include <QAudioOutput>
#include <QPermissions>
#include <QCoreApplication>
#include <QMediaDevices>
#include <QVideoFrame>
#include <QSettings>
#include <algorithm>
#include <cmath>

GestureCamera::GestureCamera(QMediaPlayer &player,QAudioOutput &audio,QObject *parent)
    : QObject(parent),player_(player),audio_(audio) {
    clock_.start();
    setHoldMs(QSettings().value("gestures/hold",550).toInt());
    session_.setVideoSink(&sink_);
    connect(&sink_,&QVideoSink::videoFrameChanged,this,&GestureCamera::consume);
    connect(&player_, &QMediaPlayer::sourceChanged, this, [this] {
        motions_.reset();
        // Drop in-flight poses captured while another video was playing.
        ignorePosesThrough_ = clock_.elapsed();
    });
}
GestureCamera::~GestureCamera(){
    stop();
    if(workerThread_.isRunning()){
        QMetaObject::invokeMethod(worker_,[this]{model_.reset();},Qt::BlockingQueuedConnection);
        workerThread_.quit();workerThread_.wait();
    }
}
void GestureCamera::setHoldMs(int value) {
    if(value!=350&&value!=550&&value!=850)value=550;
    if(holdMs_==value)return;
    holdMs_=value;
    motions_.reset();
    QSettings().setValue("gestures/hold",holdMs_);
    emit changed();
}
void GestureCamera::setPractice(bool on) {
    if (practice_ == on) return;
    practice_ = on;
    motions_.reset();
    // A pose captured in one mode must not run as an action in the other.
    ignorePosesThrough_ = clock_.elapsed();
    if (active_)
        status_ = practice_ ? QStringLiteral("手势练习 · 等待手势")
                            : QStringLiteral("摄像头开启 · 等待手势");
    emit changed();
}
void GestureCamera::message(const QString &value){
    if (status_!=value){status_=value;emit changed();}
}
void GestureCamera::toggle(){
    if(active_||permissionPending_){stop();return;}
    auto *app=QCoreApplication::instance();
    QCameraPermission request;
    switch(app->checkPermission(request)) {
    case Qt::PermissionStatus::Granted: start();break;
    case Qt::PermissionStatus::Denied: message(QStringLiteral("系统未允许访问摄像头"));break;
    default:
        permissionPending_=true;
        const auto requestGeneration = ++generation_;
        message(QStringLiteral("等待摄像头权限"));
        app->requestPermission(request,this,[this, requestGeneration](const QPermission &reply){
            if(!permissionPending_ || requestGeneration != generation_)return;
            permissionPending_=false;
            if(reply.status()==Qt::PermissionStatus::Granted)start();
            else message(QStringLiteral("系统未允许访问摄像头"));
        });
    }
}
void GestureCamera::start(){
    const auto device=QMediaDevices::defaultVideoInput();
    if(device.isNull()){message(QStringLiteral("没有找到摄像头"));return;}
    if(!worker_){
        worker_=new QObject;
        worker_->moveToThread(&workerThread_);
        connect(&workerThread_,&QThread::finished,worker_,&QObject::deleteLater);
        workerThread_.start();
    }
    active_=true;
    const auto cameraGeneration = ++generation_;
    camera_=std::make_unique<QCamera>(device);
    // Prefer a modest camera stream; playback resolution is independent of inference.
    float best=1e8;
    QCameraFormat selected;
    for(const auto &candidate:device.videoFormats()){
        const auto size=candidate.resolution();
        const auto score=std::abs(size.width()-640)+std::abs(size.height()-480)
                      +10*std::abs(std::min<double>(30,candidate.maxFrameRate())-24);
        if(score<best){best=score;selected=candidate;}
    }
    if(!selected.isNull())camera_->setCameraFormat(selected);
    connect(camera_.get(),&QCamera::errorOccurred,this,[this, cameraGeneration](QCamera::Error,const QString &){
        QMetaObject::invokeMethod(this, [this, cameraGeneration] {
            if (!active_ || cameraGeneration != generation_) return;
            stop();
            message(QStringLiteral("摄像头无法启动"));
        }, Qt::QueuedConnection);
    });
    session_.setCamera(camera_.get());
    camera_->start();
    message(QStringLiteral("摄像头开启 · 正在准备"));
    emit changed();
}
void GestureCamera::stop(){
    permissionPending_=false;
    if(!active_){message(QStringLiteral("手势关闭"));return;}
    active_=false; ++generation_;
    if(camera_)camera_->stop();
    session_.setCamera(nullptr);camera_.reset();
    motions_.reset();
    if(worker_)QMetaObject::invokeMethod(worker_,[this]{model_.reset();},Qt::QueuedConnection);
    message(QStringLiteral("手势关闭"));
    emit changed();
}
void GestureCamera::consume(const QVideoFrame &frame){
    const auto now=clock_.elapsed();
    if(!active_||busy_||!frame.isValid()||now-lastFrame_<80)return;
    QImage image=frame.toImage();
    if(image.isNull())return;
    if(image.width()>480||image.height()>360)image=image.scaled(480,360,Qt::KeepAspectRatio,Qt::FastTransformation);
    lastFrame_=now;busy_=true;const auto generation=generation_;
    // Keep at most one frame in flight: never queue unbounded camera storage.
    QMetaObject::invokeMethod(worker_,[this,image=std::move(image),now,generation]{
        if(!model_)model_=std::make_unique<HandModel>(QCoreApplication::applicationDirPath()+"/gestures");
        const bool ready=model_->ready();
        auto pose=ready?model_->detect(image,now):std::optional<Pose>{};
        QMetaObject::invokeMethod(this,[this,ready,pose,now,generation]{
            busy_=false;
            if(generation!=generation_||!active_||now<=ignorePosesThrough_)return;
            if(!ready){stop();message(QStringLiteral("本地手势模型不可用"));return;}
            // Never act on an old pose after a CPU stall or long model startup.
            const auto delivered = clock_.elapsed();
            if (delivered - now > 350) apply(std::nullopt, delivered);
            else apply(pose, now);
        },Qt::QueuedConnection);
    },Qt::QueuedConnection);
}
void GestureCamera::apply(const std::optional<Pose> &pose, qint64 now) {
    using Phase = GestureState::Phase;
    const auto motion = motions_.update(pose, now, holdMs_);
    if (practice_) {
        // Use the same recognizer, but never reach any player or audio action.
        switch (motion.phase) {
        case Phase::Waiting: message(QStringLiteral("手势练习 · 等待手势")); break;
        case Phase::Holding: message(QStringLiteral("手势练习 · 保持张掌")); break;
        case Phase::Toggled: message(QStringLiteral("手势练习 · 已识别张掌")); break;
        case Phase::Pinched: message(QStringLiteral("手势练习 · 已识别捏合")); break;
        case Phase::Seek: message(QStringLiteral("手势练习 · 已识别水平移动")); break;
        case Phase::Volume: message(QStringLiteral("手势练习 · 已识别垂直移动")); break;
        case Phase::Unchanged: break;
        }
        return;
    }
    switch (motion.phase) {
    case Phase::Waiting: message(QStringLiteral("摄像头开启 · 等待手势")); break;
    case Phase::Holding: message(QStringLiteral("保持手掌张开")); break;
    case Phase::Toggled:
        if (!player_.source().isEmpty()) {
            if (player_.playbackState() == QMediaPlayer::PlayingState) player_.pause();
            else player_.play();
            message(QStringLiteral("手势 · 播放 / 暂停"));
        }
        break;
    case Phase::Pinched:
        seekAnchor_ = player_.position();
        volumeAnchor_ = audio_.isMuted() ? 0 : audio_.volume();
        message(QStringLiteral("已捏合 · 移动手指"));
        break;
    case Phase::Seek:
        if (player_.isSeekable()) {
            const auto span = std::clamp<qint64>(player_.duration(), 10000, 120000);
            const auto target = std::clamp<qint64>(seekAnchor_ + qint64(motion.delta * span * 2),
                                                  0, player_.duration());
            const auto current = player_.position();

            if (target != current && (target == 0 || target == player_.duration() ||
                                      qAbs(target - current) > 160)) player_.setPosition(target);
            message(QStringLiteral("手势 · 进度"));
        }
        break;
    case Phase::Volume:
        audio_.setMuted(false);
        audio_.setVolume(std::clamp(volumeAnchor_ - motion.delta * 2.2f, 0.f, 1.f));
        message(QStringLiteral("手势 · 音量"));
        break;
    case Phase::Unchanged: break;
    }
}
