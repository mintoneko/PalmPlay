#pragma once
#include "ResumeStore.h"
#include <QMediaPlayer>
#include <QMediaMetaData>
#include <QSize>
#include <QObject>
#include <QStringList>

class PlaybackLifecycle final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList audioLabels READ audioLabels NOTIFY tracksChanged)
    Q_PROPERTY(QStringList subtitleLabels READ subtitleLabels NOTIFY tracksChanged)
    Q_PROPERTY(QString videoDetails READ videoDetails NOTIFY videoDetailsChanged)
    Q_PROPERTY(bool softwareDecoding READ softwareDecoding WRITE setSoftwareDecoding NOTIFY softwareDecodingChanged)
    Q_PROPERTY(bool softwareDecodingAtLaunch READ softwareDecodingAtLaunch CONSTANT)
    Q_PROPERTY(bool autoAdvance READ autoAdvance WRITE setAutoAdvance NOTIFY autoAdvanceChanged)
    Q_PROPERTY(bool cropVideo READ cropVideo WRITE setCropVideo NOTIFY cropVideoChanged)
    Q_PROPERTY(bool keepControlsVisible READ keepControlsVisible WRITE setKeepControlsVisible NOTIFY keepControlsVisibleChanged)
    Q_PROPERTY(bool resumeEnabled READ resumeEnabled WRITE setResumeEnabled NOTIFY resumeEnabledChanged)
public:
    PlaybackLifecycle(QMediaPlayer &player, ResumeStore &history, QSettings &settings,
                      bool softwareDecodingAtLaunch, QObject *parent=nullptr)
        : QObject(parent), player_(player), history_(history), settings_(settings),
          softwareDecodingAtLaunch_(softwareDecodingAtLaunch) {
        connect(&player_, &QMediaPlayer::tracksChanged, this, &PlaybackLifecycle::tracksChanged);
        connect(&player_, &QMediaPlayer::metaDataChanged, this, &PlaybackLifecycle::videoDetailsChanged);
    }
    QStringList audioLabels() const { return labels(player_.audioTracks(), QStringLiteral("音轨")); }
    QStringList subtitleLabels() const { return labels(player_.subtitleTracks(), QStringLiteral("字幕轨")); }
    QString videoDetails() const {
        const auto metadata = player_.metaData();
        QStringList parts;
        const auto size = metadata.value(QMediaMetaData::Resolution).toSize();
        if (!size.isEmpty()) parts.append(QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
        const auto codec = metadata.stringValue(QMediaMetaData::VideoCodec).trimmed();
        if (!codec.isEmpty()) parts.append(codec);
        return parts.join(QStringLiteral(" · "));
    }
    bool softwareDecoding() const { return settings_.value("playback/softwareDecoding", false).toBool(); }
    bool softwareDecodingAtLaunch() const { return softwareDecodingAtLaunch_; }
    void setSoftwareDecoding(bool value) {
        if (softwareDecoding() == value) return;
        settings_.setValue("playback/softwareDecoding", value);
        emit softwareDecodingChanged();
    }
    bool autoAdvance() const { return settings_.value("playback/autoAdvance", true).toBool(); }
    void setAutoAdvance(bool value) {
        if (autoAdvance() == value) return;
        settings_.setValue("playback/autoAdvance", value);
        emit autoAdvanceChanged();
    }
    bool cropVideo() const { return settings_.value("appearance/cropVideo", false).toBool(); }
    void setCropVideo(bool value) {
        if (cropVideo() == value) return;
        settings_.setValue("appearance/cropVideo", value);
        emit cropVideoChanged();
    }
    bool keepControlsVisible() const {
        return settings_.value("appearance/keepControlsVisible", false).toBool();
    }
    void setKeepControlsVisible(bool value) {
        if (keepControlsVisible() == value) return;
        settings_.setValue("appearance/keepControlsVisible", value);
        emit keepControlsVisibleChanged();
    }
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
    void cropVideoChanged();
    void keepControlsVisibleChanged();
    void resumeEnabledChanged();
    void autoAdvanceChanged();
    void softwareDecodingChanged();
    void tracksChanged();
    void videoDetailsChanged();
private:
    static QStringList labels(const QList<QMediaMetaData> &tracks, const QString &prefix) {
        QStringList names;
        for (qsizetype i = 0; i < tracks.size(); ++i) {
            const auto &metadata = tracks.at(i);
            // Preserve track identity even when tags are missing or duplicated.
            QStringList parts{QStringLiteral("%1 %2").arg(prefix).arg(i + 1)};
            const auto title = metadata.stringValue(QMediaMetaData::Title).simplified().left(64);
            const auto language = metadata.stringValue(QMediaMetaData::Language).simplified().left(24);
            if (!title.isEmpty()) parts.append(title);
            if (!language.isEmpty() && language.compare(title, Qt::CaseInsensitive) != 0)
                parts.append(language);
            names.append(parts.join(QStringLiteral(" · ")));
        }
        return names;
    }

    QMediaPlayer &player_;
    ResumeStore &history_;
    QSettings &settings_;
    const bool softwareDecodingAtLaunch_;
};
