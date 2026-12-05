#pragma once
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QVariantList>
#include <optional>

class CaptionTrack;
class GestureCamera;
class PlaybackLifecycle;
class QAudioOutput;
class QGuiApplication;
class QMediaPlayer;

// Keep integration checks separate from normal player startup.
class SmokeCases final {
public:
    explicit SmokeCases(QCommandLineParser &args);
    bool enabled() const;
    std::optional<int> early(QGuiApplication &app, CaptionTrack &captions) const;
    std::optional<int> run(QGuiApplication &app, QMediaPlayer &player, QAudioOutput &audio,
                           PlaybackLifecycle &lifecycle, GestureCamera &gestures, CaptionTrack &captions,
                           QObject *window, const QVariantList &startupFiles) const;

private:
    QCommandLineParser &args;
    QCommandLineOption recovery{"recovery-smoke", "Check recovery from an invalid playlist item."};
    QCommandLineOption screenshot{"window-smoke", "Capture a test window and verify scaled controls.", "output.png"};
    QCommandLineOption smoke{"smoke", "Validate a decoded frame, pause, and seek.", "file"};
    QCommandLineOption demoSmoke{"demo-smoke", "Play the bundled sample through the welcome screen."};
    QCommandLineOption expect4k{"expect-4k", "Require native 3840x2160 decoded frames during smoke tests."};
    QCommandLineOption gestureSmoke{"gesture-smoke","Validate the offline model on a licensed test fixture.","image"};
    QCommandLineOption subtitleSmoke{"subtitle-smoke","Validate local SRT handling.","file"};
    QCommandLineOption launchSmoke{"launch-smoke", "Check that shell file arguments enter the playlist."};
    QCommandLineOption historySmoke{"history-smoke", "Check resume boundaries and erase settings."};
    QCommandLineOption trackSmoke{"track-smoke", "Check multi-track media selection.", "file"};
    QCommandLineOption enduranceSmoke{"endurance-smoke", "Run 600 playlist decode, pause and seek cycles."};
    QCommandLineOption repeatSmoke{"playlist-smoke", "Exercise repeated source changes and seeks."};
};
