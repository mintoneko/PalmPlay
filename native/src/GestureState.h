#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

struct Pose {
    bool palm;
    float pinch, x, y;
};

// Pure motion policy. Camera ownership and player state live in GestureCamera.
class GestureState {
public:
    using Time = std::int64_t;
    enum class Phase { Waiting, Holding, Toggled, Pinched, Seek, Volume, Unchanged };
    struct Result {
        Phase phase;
        float delta = 0;
    };

    void reset() { *this = GestureState{}; }

    Result update(const std::optional<Pose> &sample, Time now, int holdMs) {
        // A gap cannot count as continuous evidence of holding a hand pose.
        if (lastSample_ >= 0 && now - lastSample_ > 350) clearPose();
        lastSample_ = now;
        if (!sample) {
            // A dropped frame resets unconfirmed actions but should not rearm a held palm.
            if (lostSince_ < 0) lostSince_ = now;
            palmSince_ = pinchSince_ = -1;
            if (++missing_ >= 2) {
                dragging_ = false;
                axis_ = Axis::None;
            }
            if (now - lostSince_ >= 500) latched_ = false;
            return {Phase::Waiting};
        }
        lostSince_ = -1;
        missing_ = 0;
        const auto &pose = *sample;
        if (!std::isfinite(pose.pinch) || !std::isfinite(pose.x) || !std::isfinite(pose.y)) {
            clearPose();
            return {Phase::Waiting};
        }
        if (dragging_) {
            if (pose.pinch > .52f) {
                dragging_ = false;
                axis_ = Axis::None;
                pinchSince_ = -1;
                return {Phase::Waiting};
            }
            x_ += .45f * (pose.x - x_);
            y_ += .45f * (pose.y - y_);
            const float dx = x_ - anchorX_, dy = y_ - anchorY_;
            if (axis_ == Axis::None && std::max(std::abs(dx), std::abs(dy)) > .045f) {
                if (std::abs(dx) > 1.15f * std::abs(dy)) axis_ = Axis::X;
                else if (std::abs(dy) > 1.15f * std::abs(dx)) axis_ = Axis::Y;
            }
            if (axis_ == Axis::X) return {Phase::Seek, dx};
            if (axis_ == Axis::Y) return {Phase::Volume, dy};
            return {Phase::Unchanged};
        }

        if (pose.pinch < .34f) {
            palmSince_ = -1;
            latched_ = false;
            if (pinchSince_ < 0) pinchSince_ = now;
            if (now - pinchSince_ >= 100) {
                anchorX_ = x_ = pose.x;
                anchorY_ = y_ = pose.y;
                axis_ = Axis::None;
                dragging_ = true;
                return {Phase::Pinched};
            }
            return {Phase::Unchanged};
        }
        pinchSince_ = -1;
        if (!pose.palm) {
            latched_ = false;
            palmSince_ = -1;
            return {Phase::Waiting};
        }
        if (palmSince_ < 0) palmSince_ = now;
        if (!latched_ && now - palmSince_ >= holdMs && now - lastToggle_ >= 950) {
            latched_ = true;
            lastToggle_ = now;
            return {Phase::Toggled};
        }
        return {latched_ ? Phase::Unchanged : Phase::Holding};
    }

private:
    enum class Axis { None, X, Y };
    void clearPose() {
        palmSince_ = pinchSince_ = -1;
        axis_ = Axis::None;
        latched_ = dragging_ = false;
    }

    Time lastSample_ = -1, lastToggle_ = -2000, palmSince_ = -1, pinchSince_ = -1;
    Time lostSince_ = -1;
    Axis axis_ = Axis::None;
    int missing_ = 0;
    bool dragging_ = false, latched_ = false;
    float x_ = 0, y_ = 0, anchorX_ = 0, anchorY_ = 0;
};
