#include "PlaybackLifecycle.h"
#include "../tests/SmokeCases.h"
#include "ResumeStore.h"
#include "CaptionTrack.h"
#include "GestureCamera.h"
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
#include <QVariantList>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("PalmPlay");
    app.setApplicationName("PalmPlayQt");
    app.setApplicationVersion("2.0.0-preview.19");
    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption forceSoftware("software-decoding", "Disable hardware video decoding for this launch.");
    args.addOption(forceSoftware);
    SmokeCases tests(args);
    args.addPositionalArgument("video", "Local videos to open", "[video...]");
    args.process(app);
    const bool testMode = tests.enabled();
    if (testMode) app.setApplicationName("PalmPlayQtTest");

    CaptionTrack captions;
    if (const auto result = tests.early(app, captions)) return *result;
    QSettings settings;
    const bool forceSoftwareDecoding = args.isSet(forceSoftware) ||
        (!testMode && settings.value("playback/softwareDecoding", false).toBool());
    // Qt FFmpeg reads this setting when its backend initializes.
    // A one-off command-line override does not persist the preference.
    if (forceSoftwareDecoding) {
        qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", ",");
        if (testMode) qInfo() << "Compatibility mode: FFmpeg hardware decoding disabled";
    }
    QMediaPlayer player;
    QAudioOutput audio;
    player.setAudioOutput(&audio);
    ResumeStore history(settings);
    PlaybackLifecycle lifecycle(player, history, settings, forceSoftwareDecoding);
    bool restored = false;
    const auto savePosition = [&] { history.save(player.source(), player.duration(), player.position()); };
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, savePosition);
    QObject::connect(&player, &QMediaPlayer::sourceChanged, &app, [&] { restored = false; });
    const auto tryRestore = [&] {
        if (!player.isSeekable() || restored || player.duration() <= 0 || testMode) return;
        restored = true;
        const auto resume = history.restore(player.source(), player.duration());
        if (resume > 0) player.setPosition(resume);
    };
    QObject::connect(&player, &QMediaPlayer::seekableChanged, &app, tryRestore);
    QObject::connect(&player, &QMediaPlayer::durationChanged, &app, tryRestore);
    if (!testMode) {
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
    QStringList unavailableFiles;
    for (const QString &name : args.positionalArguments()) {
        const QFileInfo f(name);
        if (f.isFile() && f.isReadable()) startupFiles.append(QUrl::fromLocalFile(f.absoluteFilePath()));
        else if (unavailableFiles.size() < 4) unavailableFiles.append(f.fileName().left(80));
    }
    const QFileInfo sample(app.applicationDirPath() + "/Dusk Orbit.mp4");
    engine.rootContext()->setContextProperty("bundledSample",
        sample.isFile() && sample.isReadable() ? QUrl::fromLocalFile(sample.absoluteFilePath()) : QUrl{});
    engine.rootContext()->setContextProperty("startupFiles", startupFiles);
    engine.rootContext()->setContextProperty("unavailableFiles", unavailableFiles);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 2;

    if (const auto result = tests.run(app, player, audio, lifecycle, gestures, captions,
                                      engine.rootObjects().first(), startupFiles))
        return *result;
    return app.exec();
}
