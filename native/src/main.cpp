#include <QAudioOutput>
#include <QCommandLineParser>
#include <QDebug>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMediaPlayer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("PalmPlay");
    app.setApplicationName("PalmPlayQt");
    app.setApplicationVersion("2.0.0-preview.1");
    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption smoke("smoke", "Validate a decoded frame, pause, and seek.", "file");
    args.addOption(smoke);
    args.addPositionalArgument("video", "Local video to open");
    args.process(app);

    QMediaPlayer player;
    QAudioOutput audio;
    player.setAudioOutput(&audio);
    audio.setVolume(.72);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("enginePlayer", &player);
    engine.rootContext()->setContextProperty("engineAudio", &audio);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 2;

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
    } else if (!args.positionalArguments().isEmpty()) {
        player.setSource(QUrl::fromLocalFile(QFileInfo(args.positionalArguments().first()).absoluteFilePath()));
        player.play();
    }
    return app.exec();
}
