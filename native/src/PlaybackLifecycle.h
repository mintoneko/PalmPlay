#pragma once
#include "ResumeStore.h"
#include <QMediaPlayer>
#include <QObject>

class PlaybackLifecycle final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool resumeEnabled READ resumeEnabled WRITE setResumeEnabled NOTIFY resumeEnabledChanged)
public:
    PlaybackLifecycle(QMediaPlayer &player, ResumeStore &history, QObject *parent=nullptr)
        : QObject(parent), player_(player), history_(history) {}
    bool resumeEnabled() const { return history_.enabled(); }
    void setResumeEnabled(bool enabled) {
        if (history_.enabled() == enabled) return;
        history_.setEnabled(enabled);
        emit resumeEnabledChanged();
    }
    Q_INVOKABLE void capture() {
        history_.save(player_.source(), player_.duration(), player_.position());
    }
signals:
    void resumeEnabledChanged();
private:
    QMediaPlayer &player_;
    ResumeStore &history_;
};
