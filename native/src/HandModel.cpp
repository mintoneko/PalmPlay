#include "HandModel.h"
#include <QDir>
#include <QFile>
#include <cmath>
#include <algorithm>

HandModel::HandModel(const QString &directory)
    : library_(QDir(directory).filePath(
#ifdef Q_OS_WIN
        "libmediapipe.dll"
#else
        "libmediapipe.so"
#endif
      )) {
    // Only these symbols form our dependency on the SDK C ABI. No Python is shipped.
    if (!library_.load()) return;
    create_ = reinterpret_cast<decltype(create_)>(library_.resolve("MpHandLandmarkerCreate"));
    close_ = reinterpret_cast<decltype(close_)>(library_.resolve("MpHandLandmarkerClose"));
    detect_ = reinterpret_cast<decltype(detect_)>(library_.resolve("MpHandLandmarkerDetectForVideo"));
    freeResult_ = reinterpret_cast<decltype(freeResult_)>(library_.resolve("MpHandLandmarkerCloseResult"));
    newImage_ = reinterpret_cast<decltype(newImage_)>(library_.resolve("MpImageCreateFromUint8Data"));
    freeImage_ = reinterpret_cast<decltype(freeImage_)>(library_.resolve("MpImageFree"));
    if (!create_||!close_||!detect_||!freeResult_||!newImage_||!freeImage_) return;
    QFile file(QDir(directory).filePath("hand_landmarker.task"));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 20*1024*1024) return;
    modelData_=file.readAll();
    HandLandmarkerOptions opts{};
    opts.base_options.model_asset_buffer=modelData_.constData();
    opts.base_options.model_asset_buffer_count=unsigned(modelData_.size());
    opts.base_options.delegate=CPU;
    opts.running_mode=VIDEO;
    opts.num_hands=1;
    opts.min_hand_detection_confidence=.60;
    opts.min_hand_presence_confidence=.56;
    opts.min_tracking_confidence=.55;
    if (create_(&opts,&model_,nullptr)!=kMpOk) model_=nullptr;
}
HandModel::~HandModel() { if (model_) close_(model_,nullptr); }
std::optional<Pose> HandModel::detect(const QImage &input, qint64 timestamp) {
    if (!model_||input.isNull()) return {};
    // RGBA8888 has no row padding and keeps camera-driver-specific formats out of the ABI.
    const auto rgba=input.convertToFormat(QImage::Format_RGBA8888);
    MpImagePtr image=nullptr;
    if(newImage_(kMpImageFormatSrgba,rgba.width(),rgba.height(),rgba.constBits(),
                 int(rgba.sizeInBytes()),&image,nullptr)!=kMpOk) return {};
    HandLandmarkerResult result{};
    const auto code=detect_(model_,image,nullptr,timestamp,&result,nullptr);
    freeImage_(image);
    if(code!=kMpOk) return {};
    std::optional<Pose> pose;
    if(result.hand_landmarks_count&&result.hand_landmarks[0].landmarks_count>=21){
        const auto *p=result.hand_landmarks[0].landmarks;
        const float aspect=float(rgba.width())/rgba.height();
        const auto dist=[p,aspect](int a,int b){return std::hypot((p[a].x-p[b].x)*aspect,p[a].y-p[b].y);};
        const float scale=std::max(.001f,.5f*(dist(0,9)+dist(5,17)));
        bool palm=dist(4,5)>.4f*scale;
        for(int a:{5,9,13,17}){
            const int b=a+1,c=a+3;
            const float ux=(p[b].x-p[a].x)*aspect,uy=p[b].y-p[a].y;
            const float vx=(p[c].x-p[b].x)*aspect,vy=p[c].y-p[b].y;
            palm &= ux*vx+uy*vy>.64f*std::hypot(ux,uy)*std::hypot(vx,vy) &&
                    dist(0,c)>dist(0,b)+.13f*scale;
        }
        pose=Pose{palm,dist(4,8)/scale,1-(p[4].x+p[8].x)/2,(p[4].y+p[8].y)/2};
    }
    freeResult_(&result);
    return pose;
}
