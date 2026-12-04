#include "PlaybackLifecycle.h"
#include "PlaylistSmoke.h"
#include "ResumeStore.h"
#include <QTemporaryDir>
#include "CaptionTrack.h"
#include "GestureCamera.h"
#include <QPainter>
#include <QAudioOutput>
#include <QCommandLineParser>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMediaPlayer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QSettings>
#include <algorithm>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVariantList>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("PalmPlay");
    app.setApplicationName("PalmPlayQt");
    app.setApplicationVersion("2.0.0-preview.11");
    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption smoke("smoke", "Validate a decoded frame, pause, and seek.", "file");
    args.addOption(smoke);
    const QCommandLineOption expect4k("expect-4k", "Require native 3840x2160 decoded frames during smoke tests.");
    args.addOption(expect4k);
    const QCommandLineOption gestureSmoke("gesture-smoke","Validate the offline model on a licensed test fixture.","image");
    args.addOption(gestureSmoke);
    const QCommandLineOption subtitleSmoke("subtitle-smoke","Validate local SRT handling.","file");
    args.addOption(subtitleSmoke);
    const QCommandLineOption launchSmoke("launch-smoke", "Check that shell file arguments enter the playlist.");
    args.addOption(launchSmoke);
    args.addOption(QCommandLineOption("launch-caption", "Subtitle fixture for the launch smoke test.", "file"));
    const QCommandLineOption historySmoke("history-smoke", "Check resume boundaries and erase settings.");
    args.addOption(historySmoke);
    const QCommandLineOption trackSmoke("track-smoke", "Check multi-track media selection.", "file");
    args.addOption(trackSmoke);
    const QCommandLineOption repeatSmoke("playlist-smoke", "Exercise repeated source changes and seeks.");
    args.addOption(repeatSmoke);
    args.addPositionalArgument("video", "Local videos to open", "[video...]");
    args.process(app);
    if (args.isSet(smoke) || args.isSet(launchSmoke) || args.isSet(trackSmoke) || args.isSet(repeatSmoke))
        app.setApplicationName("PalmPlayQtTest");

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
    CaptionTrack captions;
    if(args.isSet(subtitleSmoke)){
        if(!captions.load(QUrl::fromLocalFile(QFileInfo(args.value(subtitleSmoke)).absoluteFilePath())))return 12;
        captions.update(750);
        const bool inside=captions.text()==QStringLiteral("PalmPlay subtitle check");
        captions.update(1600);
        const bool expired=captions.text().isEmpty();
        captions.setDelay(500);
        const bool delayed=!captions.text().isEmpty();
        captions.update(2050);
        const bool pass=inside&&expired&&delayed&&captions.text().isEmpty();
        qInfo()<<"Local SRT timed cue passed:"<<pass;
        return pass?0:13;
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
        return pass ? 0 : 15;
    }
    QMediaPlayer player;
    QAudioOutput audio;
    player.setAudioOutput(&audio);
    QSettings settings;
    ResumeStore history(settings);
    PlaybackLifecycle lifecycle(player, history, settings);
    bool restored = false;
    const auto savePosition = [&] { history.save(player.source(), player.duration(), player.position()); };
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, savePosition);
    QObject::connect(&player, &QMediaPlayer::sourceChanged, &app, [&] { restored = false; });
    const auto tryRestore = [&] {
        if (!player.isSeekable() || restored || player.duration() <= 0 || args.isSet(smoke) || args.isSet(launchSmoke) || args.isSet(repeatSmoke)) return;
        restored = true;
        const auto resume = history.restore(player.source(), player.duration());
        if (resume > 0) player.setPosition(resume);
    };
    QObject::connect(&player, &QMediaPlayer::seekableChanged, &app, tryRestore);
    QObject::connect(&player, &QMediaPlayer::durationChanged, &app, tryRestore);
    if (!args.isSet(smoke)) {
        audio.setMuted(settings.value("playback/muted", false).toBool());
        QObject::connect(&audio, &QAudioOutput::mutedChanged, &app, [&](bool muted) {
            settings.setValue("playback/muted", muted);
        });
    }
    audio.setVolume(std::clamp(settings.value("playback/volume", .72).toFloat(),0.0f,1.0f));
    QObject::connect(&audio,&QAudioOutput::volumeChanged,&app,[&](float volume){
        settings.setValue("playback/volume",volume);
    });
    GestureCamera gestures(player,audio);
    QObject::connect(&player,&QMediaPlayer::positionChanged,&captions,&CaptionTrack::update);
    QObject::connect(&player,&QMediaPlayer::sourceChanged,&captions,&CaptionTrack::reset);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("enginePlayer", &player);
    engine.rootContext()->setContextProperty("engineAudio", &audio);
    engine.rootContext()->setContextProperty("lifecycle", &lifecycle);
    QTimer savePeriod;
    savePeriod.setInterval(8000);
    QObject::connect(&savePeriod,&QTimer::timeout,&app,[&] {
        if (player.playbackState()==QMediaPlayer::PlayingState) savePosition();
    });
    savePeriod.start();
    engine.rootContext()->setContextProperty("gestureCamera", &gestures);
    engine.rootContext()->setContextProperty("localCaptions", &captions);
    QVariantList startupFiles;
    for (const QString &name : args.positionalArguments()) {
        const QFileInfo f(name);
        if (f.isFile()) startupFiles.append(QUrl::fromLocalFile(f.absoluteFilePath()));
    }
    engine.rootContext()->setContextProperty("startupFiles", startupFiles);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 2;

    if (args.isSet(repeatSmoke))
        return playlistSmoke(app, player, audio, engine.rootObjects().first(), startupFiles);

    if (args.isSet(launchSmoke)) {
        auto *window = engine.rootObjects().first();
        const auto count = window->property("itemCount").toInt();
        const auto current = window->property("current").toInt();
        const bool passed = startupFiles.size() == 2 && count == 2 && current == 0
                            && player.source() == startupFiles.first().toUrl();
        const bool cameraControlReady = window->findChild<QObject *>("gestureSwitch") && !gestures.active();
        // Verify the breakpoint without relying on window-manager resize events in CI.
        QVariant narrow, wide;
        const bool compactLayout =
            QMetaObject::invokeMethod(window, "compactAt", Q_RETURN_ARG(QVariant, narrow),
                                      Q_ARG(QVariant, QVariant(640))) && narrow.toBool() &&
            QMetaObject::invokeMethod(window, "compactAt", Q_RETURN_ARG(QVariant, wide),
                                      Q_ARG(QVariant, QVariant(1160))) && !wide.toBool();
        const auto *videoSurface = window->findChild<QObject *>("videoSurface");
        const int originalFill = videoSurface ? videoSurface->property("fillMode").toInt() : -1;
        window->setProperty("cropVideo", true);
        const bool scaleChanged = videoSurface && originalFill != videoSurface->property("fillMode").toInt();
        window->setProperty("cropVideo", false);
        qInfo() << "Compact layout and aspect crop:" << compactLayout << scaleChanged;
        if (!passed || !cameraControlReady || !compactLayout || !scaleChanged) return 14;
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
        QObject::connect(&player, &QMediaPlayer::mediaStatusChanged, &app, [&](auto status) {
            if (status != QMediaPlayer::LoadedMedia) return;
            QTimer::singleShot(0, &app, [&] {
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
        QTimer::singleShot(12000, &app, [&] { app.exit(17); });
        return app.exec();
    }
    bool checked = false;
    if (args.isSet(smoke)) {
        auto *sink = player.videoSink();
        if (!sink) return 3;
        audio.setMuted(true);
        QObject::connect(sink, &QVideoSink::videoFrameChanged, &app, [&](const QVideoFrame &frame) {
            if (!frame.isValid() || checked) return;
            checked = true;
            if (frame.width() < 10 || frame.height() < 10 ||
                (args.isSet(expect4k) && frame.size() != QSize(3840, 2160))) {
                qWarning() << "Unexpected decoded frame size:" << frame.size();
                app.exit(4); return;
            }
            qInfo() << "Decoded native frame size:" << frame.size();
            QTimer::singleShot(130, &app, [&] {
                player.pause();
                QTimer::singleShot(250, &app, [&] {
                    if (player.playbackState() != QMediaPlayer::PausedState || !player.isSeekable()) {
                        app.exit(5); return;
                    }
                    player.setPosition(950);
                    QTimer::singleShot(400, &app, [&] {
                        auto *window = engine.rootObjects().first();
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
        QObject::connect(&player, &QMediaPlayer::errorOccurred, &app, [&](auto, const QString &s) {
            qWarning() << "Qt playback test:" << s;
            app.exit(8);
        });
        player.setSource(QUrl::fromLocalFile(QFileInfo(args.value(smoke)).absoluteFilePath()));
        player.play();
        QTimer::singleShot(25000, &app, [&] { qWarning() << "Qt playback test timed out"; app.exit(7); });
    }
    return app.exec();
}
