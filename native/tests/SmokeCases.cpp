#include "SmokeCases.h"
#include "PlaylistSmoke.h"
#include "../src/CaptionTrack.h"
#include "../src/GestureCamera.h"
#include "../src/PlaybackLifecycle.h"
#include "../src/ResumeStore.h"
#include <QAudioOutput>
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <QGuiApplication>
#include <QPainter>
#include <QQuickWindow>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>

SmokeCases::SmokeCases(QCommandLineParser &parser) : args(parser) {
    args.addOption(screenshot);
    args.addOption(recovery);
    args.addOption(smoke);
    args.addOption(demoSmoke);
    args.addOption(expect4k);
    args.addOption(gestureSmoke);
    args.addOption(subtitleSmoke);
    args.addOption(launchSmoke);
    args.addOption(QCommandLineOption("launch-caption", "Subtitle fixture for the launch smoke test.", "file"));
    args.addOption(historySmoke);
    args.addOption(trackSmoke);
    args.addOption(repeatSmoke);
    args.addOption(enduranceSmoke);
}

bool SmokeCases::enabled() const {
    return args.isSet(smoke) || args.isSet(demoSmoke) || args.isSet(launchSmoke) || args.isSet(trackSmoke) ||
           args.isSet(repeatSmoke) || args.isSet(enduranceSmoke) || args.isSet(gestureSmoke) || args.isSet(subtitleSmoke) ||
           args.isSet(historySmoke) || args.isSet(screenshot) || args.isSet(recovery);
}

std::optional<int> SmokeCases::early(QGuiApplication &app, CaptionTrack &captions) const {
    if (args.isSet(gestureSmoke)) {
        QImage image(args.value(gestureSmoke));
        if(image.isNull()) return 9;
        const QImage left=image.copy(0,0,image.width()/2,image.height()).scaled(360,382);
        QImage composite(640,480,QImage::Format_RGBA8888); composite.fill(QColor("#24242b"));
        { QPainter painter(&composite); painter.drawImage(140,45,left); }
        HandModel model(app.applicationDirPath()+"/gestures");
        if(!model.ready()){qWarning()<<"Gesture runtime failed to initialize";return 10;}
        for(int i=0;i<10;i++){
            const auto pose=model.detect(composite,120*(i+1));
            if(pose&&pose->palm){qInfo()<<"Offline MediaPipe recognized an open palm";return 0;}
        }
        qWarning()<<"Expected open palm not detected";return 11;
    }
    if(args.isSet(subtitleSmoke)){
        if(!captions.load(QUrl::fromLocalFile(QFileInfo(args.value(subtitleSmoke)).absoluteFilePath())))return 12;
        captions.update(750);
        const bool inside=captions.text()==QStringLiteral("PalmPlay subtitle check");
        captions.update(1600);
        const bool expired=captions.text().isEmpty();
        captions.setDelay(500);
        const bool delayed=!captions.text().isEmpty();
        captions.update(2050);
        const bool srt=inside&&expired&&delayed&&captions.text().isEmpty();
        qInfo()<<"Local SRT timed cue passed:"<<srt;
        const QFileInfo fixture(args.value(subtitleSmoke));
        const auto vtt = QUrl::fromLocalFile(fixture.absoluteDir().filePath("demo.vtt"));
        if (!srt || !captions.load(vtt) || captions.delay() != 0) return 13;
        const auto opening = QStringLiteral("Hello & world\n<i> &lt; \u4e2d\u6587");
        captions.update(300);
        const bool skipsNotes = captions.text().isEmpty();
        captions.update(750);
        const bool cleanText = captions.text() == opening;
        captions.update(1250);
        const bool overlaps = captions.text() == opening + QStringLiteral("\nSecond subtitle");
        captions.update(1600);
        const bool expiresOne = captions.text() == QStringLiteral("Second subtitle");
        captions.update(500);
        const bool seeksBack = captions.text() == opening;
        captions.update(2000);
        const bool leavesEnd = captions.text().isEmpty();
        qInfo() << "Local WebVTT ignores notes, renders plain text and preserves overlap:"
                << skipsNotes << cleanText << overlaps << expiresOne << seeksBack << leavesEnd;
        return skipsNotes && cleanText && overlaps && expiresOne && seeksBack && leavesEnd ? 0 : 13;
    }
    if (args.isSet(historySmoke)) {
        QTemporaryDir temp;
        QSettings isolated(temp.filePath("settings.ini"), QSettings::IniFormat);
        ResumeStore history(isolated);
        const auto file = QUrl::fromLocalFile(temp.filePath("video.mp4"));
        history.save(file, 20000, 9000);
        bool pass = history.restore(file, 20000) == 9000;
        history.save(file, 20000, 19500);
        pass = pass && history.restore(file, 20000) == 0;
        history.save(file, 20000, 7000);
        history.setEnabled(false);
        history.setEnabled(true);
        pass = pass && history.restore(file, 20000) == 0;
        qInfo() << "Resume saves, skips final seconds and clears on switch-off:" << pass;
        QMediaPlayer player;
        {
            PlaybackLifecycle preferences(player, history, isolated, false);
            pass = pass && !preferences.cropVideo() && !preferences.keepControlsVisible();
            preferences.setCropVideo(true);
            preferences.setKeepControlsVisible(true);
            isolated.sync();
            pass = pass && isolated.status() == QSettings::NoError;
        }
        QSettings reopened(temp.filePath("settings.ini"), QSettings::IniFormat);
        ResumeStore reopenedHistory(reopened);
        const PlaybackLifecycle reopenedPreferences(player, reopenedHistory, reopened, false);
        const bool appearanceSaved = reopenedPreferences.cropVideo() &&
                                     reopenedPreferences.keepControlsVisible();
        qInfo() << "Appearance preferences survive reopening:" << appearanceSaved;
        pass = pass && appearanceSaved;
        return pass ? 0 : 15;
    }
    return std::nullopt;
}

std::optional<int> SmokeCases::run(QGuiApplication &app, QMediaPlayer &player, QAudioOutput &audio,
                                    PlaybackLifecycle &lifecycle, GestureCamera &gestures, CaptionTrack &captions,
                                    QObject *window, const QVariantList &startupFiles) const {
    QObject lifetime;
    if (args.isSet(recovery)) {
        auto *sink = player.videoSink();
        if (!sink || startupFiles.size() != 2) return 28;
        audio.setMuted(true);
        QTimer poll;
        bool recoveryStarted = false;
        QObject::connect(&poll, &QTimer::timeout, &lifetime, [&] {
            if (player.mediaStatus() != QMediaPlayer::InvalidMedia) return;
            poll.stop();
            const bool explainsFailure = window->property("playbackProblem").toBool() &&
                window->property("problem").toString().contains("invalid-fixture.mp4");
            auto *compatibility = window->findChild<QQuickItem *>("playbackCompatibilityHint");
            if (!explainsFailure || !compatibility || !compatibility->isVisible()) {
                app.exit(29); return;
            }
            recoveryStarted = true;
            if (!QMetaObject::invokeMethod(window, "playbackAt", Q_ARG(QVariant, QVariant(1))))
                app.exit(30);
        });
        QObject::connect(sink, &QVideoSink::videoFrameChanged, &lifetime, [&](const QVideoFrame &frame) {
            if (!recoveryStarted || !frame.isValid()) return;
            const bool recovered = player.source() == startupFiles.at(1).toUrl() &&
                                   window->property("problem").toString().isEmpty();
            qInfo() << "Invalid input displayed a message; the next item played:" << recovered;
            app.exit(recovered ? 0 : 31);
        });
        poll.start(100);
        QTimer::singleShot(12000, &lifetime, [&] { app.exit(32); });
        return app.exec();
    }
    if (args.isSet(screenshot)) {
        auto *quickWindow = qobject_cast<QQuickWindow *>(window);
        if (!quickWindow || startupFiles.size() != 1) return 24;
        quickWindow->resize(660, 410);
        audio.setMuted(true);
        QTimer::singleShot(900, &lifetime, [&] {
            const auto fits = [&](const char *name) {
                const auto *button = window->findChild<QQuickItem *>(name);
                if (!button) { qWarning() << "Missing control:" << name; return false; }
                if (!button->isVisible() || button->width() <= 0) {
                    qWarning() << "Hidden or collapsed control:" << name << button->width();
                    return false;
                }
                const auto bounds = button->mapRectToScene(QRectF(0, 0, button->width(), button->height()));
                qInfo() << "Scaled control rectangle:" << name << bounds;
                return bounds.left() >= 0 && bounds.right() <= quickWindow->width() &&
                       bounds.top() >= 0 && bounds.bottom() <= quickWindow->height();
            };
            const auto image = quickWindow->grabWindow();
            const bool scaled = quickWindow->devicePixelRatio() >= 1.45 &&
                                image.width() > quickWindow->width() && !image.isNull();
            const bool gesture = fits("gestureSwitch");
            const bool fullscreen = fits("fullscreenButton");
            const bool buttons = gesture && fullscreen;
            // Sample the video region, not the bright control overlay. A decoded
            // frame alone is insufficient if the scene graph renders it black.
            int brightSamples = 0;
            for (int y = image.height() / 5; y < image.height() * 3 / 5; y += 5) {
                for (int x = image.width() / 10; x < image.width() * 9 / 10; x += 5) {
                    if (qGray(image.pixel(x, y)) > 55) ++brightSamples;
                }
            }
            const bool pictureVisible = brightSamples >= 25;
            const bool saved = !image.isNull() && image.save(args.value(screenshot));
            qInfo() << "Windows UI scale and visible controls:" << quickWindow->devicePixelRatio()
                    << quickWindow->size() << image.size() << buttons << saved << "nonblank video:" << pictureVisible;
            auto *menu = window->findChild<QObject *>("playbackOptions");
            if (!scaled || !buttons || !pictureVisible || !saved || !menu ||
                !QMetaObject::invokeMethod(menu, "open")) {
                app.exit(25);
                return;
            }
            QTimer::singleShot(300, &lifetime, [&, menu] {
                auto *content = qobject_cast<QQuickItem *>(menu->property("contentItem").value<QObject *>());
                if (!content || !content->isVisible()) { app.exit(26); return; }
                const auto bounds = content->mapRectToScene(QRectF(0, 0, content->width(), content->height()));
                const bool menuFits = menu->property("count").toInt() == 7 && bounds.left() >= 0 &&
                    bounds.top() >= 0 && bounds.bottom() <= quickWindow->height() &&
                    bounds.right() <= quickWindow->width();
                qInfo() << "Compact settings menu:" << bounds << menu->property("count") << menuFits;
                if (menuFits) quickWindow->grabWindow().save(args.value(screenshot) + ".menu.png");
                app.exit(menuFits ? 0 : 27);
            });
        });
        return app.exec();
    }
    if (args.isSet(repeatSmoke) || args.isSet(enduranceSmoke))
        return playlistSmoke(app, player, audio, window, startupFiles, args.isSet(enduranceSmoke) ? 600 : 32);

    if (args.isSet(launchSmoke)) {
        const auto count = window->property("itemCount").toInt();
        const auto current = window->property("current").toInt();
        const bool passed = startupFiles.size() == 2 && count == 2 && current == 0
                            && player.source() == startupFiles.first().toUrl();
        const bool cameraControlReady = window->findChild<QObject *>("gestureSwitch") && !gestures.active();
        const auto *practiceOption = window->findChild<QObject *>("gesturePractice");
        gestures.setPractice(true);
        audio.setVolume(0.5f);
        audio.setMuted(true);
        const auto replayVertical = [&](qint64 start) {
            gestures.apply(Pose{false, .2f, .45f, .45f}, start);
            gestures.apply(Pose{false, .2f, .45f, .45f}, start+120);
            gestures.apply(Pose{false, .2f, .45f, .15f}, start+240);
        };
        replayVertical(0);
        const bool practiceIsolated = practiceOption && practiceOption->property("checked").toBool() &&
            !gestures.active() && gestures.status() == QStringLiteral("\u624b\u52bf\u7ec3\u4e60 \u00b7 \u5df2\u8bc6\u522b\u5782\u76f4\u79fb\u52a8") &&
            audio.isMuted() && qAbs(audio.volume()-0.5f)<0.01f;
        gestures.setPractice(false);
        replayVertical(400);
        const bool controlsRestored = !audio.isMuted();
        gestures.stop();
        qInfo() << "Practice identifies a gesture without controlling audio:" << practiceIsolated << controlsRestored;
        // Verify the breakpoint without relying on window-manager resize events in CI.
        QVariant narrow, wide;
        const bool compactLayout =
            QMetaObject::invokeMethod(window, "compactAt", Q_RETURN_ARG(QVariant, narrow),
                                      Q_ARG(QVariant, QVariant(640))) && narrow.toBool() &&
            QMetaObject::invokeMethod(window, "compactAt", Q_RETURN_ARG(QVariant, wide),
                                      Q_ARG(QVariant, QVariant(1160))) && !wide.toBool();
        const auto *videoSurface = window->findChild<QObject *>("videoSurface");
        lifecycle.setCropVideo(false);
        const int originalFill = videoSurface ? videoSurface->property("fillMode").toInt() : -1;
        lifecycle.setCropVideo(true);
        const bool scaleChanged = videoSurface && originalFill != videoSurface->property("fillMode").toInt();
        lifecycle.setCropVideo(false);
        qInfo() << "Compact layout and aspect crop:" << compactLayout << scaleChanged;
        if (!passed || !cameraControlReady || !practiceIsolated || !controlsRestored || !compactLayout || !scaleChanged) return 14;
        const auto second = startupFiles.at(1);
        const auto first = startupFiles.at(0);
        bool queuePassed = QMetaObject::invokeMethod(window, "removeQueued", Q_ARG(QVariant, QVariant(1)));
        queuePassed = queuePassed && window->property("itemCount").toInt() == 1;
        queuePassed = queuePassed && QMetaObject::invokeMethod(
            window, "addFiles", Q_ARG(QVariant, QVariant(QVariantList{second})), Q_ARG(QVariant, QVariant(true)));
        queuePassed = queuePassed && window->property("itemCount").toInt() == 2
                      && player.source() == first.toUrl();
        queuePassed = queuePassed && QMetaObject::invokeMethod(window, "playbackAt", Q_ARG(QVariant, QVariant(1)));
        queuePassed = queuePassed && QMetaObject::invokeMethod(window, "clearQueued");
        queuePassed = queuePassed && window->property("itemCount").toInt() == 1
                      && window->property("current").toInt() == 0 && player.source() == second.toUrl();
        const QString subtitle = args.value("launch-caption");
        bool captionPassed = false;
        if (!subtitle.isEmpty()) {
            const auto url = QUrl::fromLocalFile(QFileInfo(subtitle).absoluteFilePath());
            captionPassed = QMetaObject::invokeMethod(
                window, "acceptFiles", Q_ARG(QVariant, QVariant(QVariantList{url})));
            captionPassed = captionPassed && !captions.label().isEmpty()
                            && player.source() == second.toUrl() && window->property("itemCount").toInt() == 1;
        }
        qInfo() << "Shell open, noninterrupting playlist edits and dropped subtitles:"
                << passed << queuePassed << captionPassed << "camera off with switch:" << cameraControlReady;
        return passed && queuePassed && captionPassed ? 0 : 14;
    }
    if (args.isSet(trackSmoke)) {
        audio.setMuted(true);
        QObject::connect(&player, &QMediaPlayer::mediaStatusChanged, &lifetime, [&](auto status) {
            if (status != QMediaPlayer::LoadedMedia) return;
            QTimer::singleShot(0, &lifetime, [&] {
                const auto audioNames = lifecycle.audioLabels();
                const auto subtitleNames = lifecycle.subtitleLabels();
                const auto details = lifecycle.videoDetails();
                const bool names = audioNames.size() == 2 && subtitleNames.size() == 2 &&
                                   audioNames.at(1).startsWith(QStringLiteral("\u97f3\u8f68 2")) &&
                                   subtitleNames.at(1).startsWith(QStringLiteral("\u5b57\u5e55\u8f68 2")) &&
                                   audioNames.at(1).contains("Japanese") &&
                                   subtitleNames.at(1).contains("Japanese") &&
                                   details.contains("160");
                player.setActiveAudioTrack(1);
                player.setActiveSubtitleTrack(1);
                const bool selectsBoth = player.activeAudioTrack() == 1 && player.activeSubtitleTrack() == 1;
                player.setActiveAudioTrack(-1);
                player.setActiveSubtitleTrack(-1);
                const bool canDisable = player.activeAudioTrack() < 0 && player.activeSubtitleTrack() < 0;
                qInfo() << "Track labels, video details and switching:" << audioNames << subtitleNames
                        << details << names << selectsBoth << canDisable;
                app.exit(names && selectsBoth && canDisable ? 0 : 16);
            });
        });
        player.setSource(QUrl::fromLocalFile(QFileInfo(args.value(trackSmoke)).absoluteFilePath()));
        QTimer::singleShot(12000, &lifetime, [&] { app.exit(17); });
        return app.exec();
    }
    bool checked = false;
    if (args.isSet(smoke) || args.isSet(demoSmoke)) {
        auto *sink = player.videoSink();
        if (!sink) return 3;
        audio.setMuted(true);
        QObject::connect(sink, &QVideoSink::videoFrameChanged, &lifetime, [&](const QVideoFrame &frame) {
            if (!frame.isValid() || checked) return;
            checked = true;
            if (frame.width() < 10 || frame.height() < 10 ||
                (args.isSet(expect4k) && frame.size() != QSize(3840, 2160))) {
                qWarning() << "Unexpected decoded frame size:" << frame.size();
                app.exit(4); return;
            }
            qInfo() << "Decoded native frame size:" << frame.size();
            QTimer::singleShot(130, &lifetime, [&] {
                player.pause();
                QTimer::singleShot(250, &lifetime, [&] {
                    if (player.playbackState() != QMediaPlayer::PausedState || !player.isSeekable()) {
                        app.exit(5); return;
                    }
                    player.setPosition(950);
                    QTimer::singleShot(400, &lifetime, [&] {
                        const bool pass = qAbs(player.position() - 950) < 280;
                        const bool markedA = QMetaObject::invokeMethod(window, "markLoop");
                        const bool a = window->property("loopA").toDouble() >= 600;
                        QMetaObject::invokeMethod(window, "setSleep",
                                                  Q_ARG(QVariant, QVariant(15)));
                        const bool armed = window->property("sleepDeadline").toDouble() > QDateTime::currentMSecsSinceEpoch();
                        QMetaObject::invokeMethod(window, "setSleep",
                                                  Q_ARG(QVariant, QVariant(0)));
                        const bool canceled = window->property("sleepDeadline").toDouble() == 0;
                        qInfo() << "First frame, pause, seek, loop mark and sleep controls:" << pass << markedA << a << armed << canceled;
                        app.exit(pass && markedA && a && armed && canceled ? 0 : 6);
                    });
                });
            });
        });
        QObject::connect(&player, &QMediaPlayer::errorOccurred, &lifetime, [&](auto, const QString &s) {
            qWarning() << "Qt playback test:" << s;
            app.exit(8);
        });
        if (args.isSet(demoSmoke)) {
            auto *button = window->findChild<QQuickItem *>("playBundledSample");
            const auto expected = QUrl::fromLocalFile(app.applicationDirPath() + "/Dusk Orbit.mp4");
            if (!button || !button->isVisible() || player.source().isValid() ||
                !QMetaObject::invokeMethod(button, "clicked") || player.source() != expected) return 33;
        } else {
            player.setSource(QUrl::fromLocalFile(QFileInfo(args.value(smoke)).absoluteFilePath()));
            player.play();
        }
        QTimer::singleShot(25000, &lifetime, [&] { qWarning() << "Qt playback test timed out"; app.exit(7); });
        return app.exec();
    }
    return std::nullopt;
}
