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
    palmStart_=-1;
    QSettings().setValue("gestures/hold",holdMs_);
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
        message(QStringLiteral("等待摄像头权限"));
        app->requestPermission(request,this,[this](const QPermission &reply){
            if(!permissionPending_)return;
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
    ++generation_;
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
    connect(camera_.get(),&QCamera::errorOccurred,this,[this](QCamera::Error,const QString &){
        QMetaObject::invokeMethod(this,[this]{stop();message(QStringLiteral("摄像头无法启动"));},Qt::QueuedConnection);
    });
    session_.setCamera(camera_.get());
    camera_->start();
    message(QStringLiteral("摄像头开启 · 正在准备"));
    emit changed();
}
void GestureCamera::stop(){
    permissionPending_=false;
    if(!active_){message(QStringLiteral("手势关闭"));return;}
    active_=false; ++generation_; busy_=false;
    if(camera_)camera_->stop();
    session_.setCamera(nullptr);camera_.reset();
    dragging_=latched_=false;palmStart_=pinchStart_=-1;axis_=0;missing_=0;lastResult_=-1000;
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
            if(generation!=generation_||!active_)return;
            busy_=false;
            if(!ready){stop();message(QStringLiteral("本地手势模型不可用"));return;}
            apply(pose,now);
        },Qt::QueuedConnection);
    },Qt::QueuedConnection);
}
void GestureCamera::apply(const std::optional<Pose>& value,qint64 now){
    if(now-lastResult_>850){palmStart_=pinchStart_=-1;latched_=dragging_=false;axis_=0;}
    lastResult_=now;
    if(!value){
        if(++missing_>=2){palmStart_=pinchStart_=-1;latched_=dragging_=false;axis_=0;}
        message(QStringLiteral("摄像头开启 · 等待手势"));return;
    }
    missing_=0;const auto p=*value;
    if(dragging_){
        if(p.pinch>.52f){dragging_=false;axis_=0;pinchStart_=-1;return;}
        x_+=.45f*(p.x-x_);y_+=.45f*(p.y-y_);
        const float dx=x_-x0_,dy=y_-y0_;
        if(axis_==0&&std::max(std::abs(dx),std::abs(dy))>.045f){
            if(std::abs(dx)>1.15f*std::abs(dy))axis_=1;
            else if(std::abs(dy)>1.15f*std::abs(dx))axis_=2;
        }
        if(axis_==1&&player_.isSeekable()){
            const auto span=std::clamp<qint64>(player_.duration(),10000,120000);
            const auto target=std::clamp<qint64>(seekAnchor_+qint64(dx*span*2),0,player_.duration());
            if(qAbs(target-player_.position())>160)player_.setPosition(target);
            message(QStringLiteral("手势 · 进度"));
        }else if(axis_==2){
            audio_.setMuted(false);audio_.setVolume(std::clamp(volumeAnchor_-dy*2.2f,0.f,1.f));
            message(QStringLiteral("手势 · 音量"));
        }
        return;
    }
    if(p.pinch<.34f){
        palmStart_=-1;latched_=false;
        if(pinchStart_<0)pinchStart_=now;
        if(now-pinchStart_>=100){
            x0_=x_=p.x;y0_=y_=p.y;axis_=0;dragging_=true;
            seekAnchor_=player_.position();volumeAnchor_=audio_.isMuted()?0:audio_.volume();
            message(QStringLiteral("已捏合 · 移动手指"));
        }
        return;
    }
    pinchStart_=-1;
    if(!p.palm){latched_=false;palmStart_=-1;message(QStringLiteral("摄像头开启 · 等待手势"));return;}
    if(palmStart_<0)palmStart_=now;
    if(!latched_&&now-palmStart_>=holdMs_&&now-lastToggle_>=950){
        latched_=true;lastToggle_=now;
        if(!player_.source().isEmpty()){
            if(player_.playbackState()==QMediaPlayer::PlayingState)player_.pause();else player_.play();
        }
        message(QStringLiteral("手势 · 播放 / 暂停"));
    }else if(!latched_)message(QStringLiteral("保持手掌张开"));
}
