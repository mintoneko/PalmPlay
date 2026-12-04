#pragma once
#include <QImage>
#include <QLibrary>
#include <QByteArray>
#include <optional>
#define MP_EXPORT
#include "mediapipe/tasks/c/vision/hand_landmarker/hand_landmarker.h"

struct Pose { bool palm; float pinch, x, y; };

class HandModel final {
public:
    explicit HandModel(const QString &directory);
    ~HandModel();
    bool ready() const { return model_ != nullptr; }
    std::optional<Pose> detect(const QImage &input, qint64 timestamp);
private:
    QLibrary library_;
    MpHandLandmarkerPtr model_ = nullptr;
    QByteArray modelData_;
    decltype(&MpHandLandmarkerCreate) create_ = nullptr;
    decltype(&MpHandLandmarkerClose) close_ = nullptr;
    decltype(&MpHandLandmarkerDetectForVideo) detect_ = nullptr;
    decltype(&MpHandLandmarkerCloseResult) freeResult_ = nullptr;
    decltype(&MpImageCreateFromUint8Data) newImage_ = nullptr;
    decltype(&MpImageFree) freeImage_ = nullptr;
};
