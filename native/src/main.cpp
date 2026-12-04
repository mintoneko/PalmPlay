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
    app.setApplicationVersion("2.0.0-preview.4");
    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption smoke("smoke", "Validate a decoded frame, pause, and seek.", "file");
    args.addOption(smoke);
    const QCommandLineOption gestureSmoke("gesture-smoke","Validate the offline model on a licensed test fixture.","image");
    args.addOption(gestureSmoke);
    const QCommandLineOption subtitleSmoke("subtitle-smoke","Validate local SRT handling.","file");
    args.addOption(subtitleSmoke);
    const QCommandLineOption launchSmoke("launch-smoke", "Check that shell file arguments enter the playlist.");
    args.addOption(launchSmoke);
    args.addPositionalArgument("video", "Local videos to open", "[video...]");
    args.process(app);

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
        const bool pass=inside&&captions.text().isEmpty();
        qInfo()<<"Local SRT timed cue passed:"<<pass;
        return pass?0:13;
    }
    QMediaPlayer player;
    QAudioOutput audio;
    player.setAudioOutput(&audio);
    QSettings settings;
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

    if (args.isSet(launchSmoke)) {
        const auto *window = engine.rootObjects().first();
        const auto count = window->property("itemCount").toInt();
        const auto current = window->property("current").toInt();
        const bool passed = startupFiles.size() == 2 && count == 2 && current == 0
                            && player.source() == startupFiles.first().toUrl();
        qInfo() << "Shell open adds both files to playlist:" << passed;
        return passed ? 0 : 14;
    }
    bool checked = false;
    if (args.isSet(smoke)) {
        auto *sink = player.videoSink();
        if (!sink) return 3;
        audio.setMuted(true);
        QObject::connect(sink, &QVideoSink::videoFrameChanged, &app, [&](const QVideoFrame &frame) {
            if (!frame.isValid() || checked) return;
            checked = true;
            if (frame.width() < 10 || frame.height() < 10) { app.exit(4); return; }
            QTimer::singleShot(130, &app, [&] {
                player.pause();
                QTimer::singleShot(250, &app, [&] {
                    if (player.playbackState() != QMediaPlayer::PausedState || !player.isSeekable()) {
                        app.exit(5); return;
                    }
                    player.setPosition(950);
                    QTimer::singleShot(400, &app, [&] {
                        const bool pass = qAbs(player.position() - 950) < 280;
                        qInfo() << "Decoded first frame, paused and seeked:" << pass;
                        app.exit(pass ? 0 : 6);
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
