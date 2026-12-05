#pragma once
#include <QAudioOutput>
#include <QGuiApplication>
#include <QDebug>
#include <QMediaPlayer>
#include <QSize>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVideoFrame>
#include <QVideoSink>

// Stress the same playlist transport as the UI, alternating two resolutions so
// a frame from the previous decoder cannot be mistaken for a successful switch.
inline int playlistSmoke(QGuiApplication &app, QMediaPlayer &player, QAudioOutput &audio,
                         QObject *window, const QVariantList &files, int cycles) {
    auto *sink = player.videoSink();
    if (!sink || files.size() != 2) return 18;
    QObject lifetime;
    audio.setMuted(true);
    int index = 0;
    int completed = 0;
    bool awaitingFrame = false;
    bool transitioning = false;
    const auto open = [&](int target) {
        index = target;
        awaitingFrame = true;
        if (!QMetaObject::invokeMethod(window, "playbackAt", Q_ARG(QVariant, QVariant(index))))
            app.exit(19);
    };
    QObject::connect(sink, &QVideoSink::videoFrameChanged, &lifetime, [&](const QVideoFrame &frame) {
        const auto expected = index == 0 ? QSize(640, 360) : QSize(320, 180);
        if (!awaitingFrame || transitioning || frame.size() != expected ||
            player.source() != files.at(index).toUrl()) return;
        awaitingFrame = false;
        transitioning = true;
        QTimer::singleShot(275, &lifetime, [&] {
            if (!player.isSeekable()) { app.exit(20); return; }
            player.pause();
            player.setPosition(850);
            QTimer::singleShot(200, &lifetime, [&] {
                if (qAbs(player.position() - 850) > 350) { app.exit(21); return; }
                if (++completed >= cycles) {
                    qInfo() << "Playlist source, resolution and pause/seek cycles:" << completed;
                    app.exit(0);
                    return;
                }
                transitioning = false;
                open(1 - index);
            });
        });
    });
    QObject::connect(&player, &QMediaPlayer::errorOccurred, &lifetime, [&](auto, const QString &issue) {
        qWarning() << "Playlist endurance test:" << issue;
        app.exit(22);
    });
    QTimer::singleShot(cycles > 32 ? 540000 : 60000, &lifetime, [&] {
        qWarning() << "Playlist endurance test timed out after cycles:" << completed;
        app.exit(23);
    });
    QTimer::singleShot(0, &lifetime, [&] {
        // The QML window starts the first file from the startup list.
        if (player.source() == files.at(0).toUrl()) awaitingFrame = true;
        else open(0);
    });
    return app.exec();
}
