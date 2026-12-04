import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import QtMultimedia

ApplicationWindow {
    id: app
    width: 1160; height: 690
    minimumWidth: 640; minimumHeight: 390
    visible: true
    title: "PalmPlay · Qt"
    color: "#080a11"
    Material.theme: Material.Dark
    Material.accent: "#bdaeff"
    property var queue: []
    property int current: -1
    property bool showList: false
    property bool uiAwake: true
    property string problem: ""
    property bool repeat: false
    readonly property bool playing: enginePlayer.playbackState === MediaPlayer.PlayingState
    readonly property bool hasMedia: enginePlayer.source.toString().length > 0
    onVisibilityChanged: if (visibility === Window.Minimized) gestureCamera.stop()
    function wake() { uiAwake = true; fade.restart() }
    function format(ms) {
        const seconds = Math.floor(Math.max(0, ms) / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }
    function toggle() {
        if (!hasMedia) { pick.open(); return }
        if (playing) enginePlayer.pause(); else enginePlayer.play()
    }
    function seek(ms) {
        if (enginePlayer.seekable)
            enginePlayer.position = Math.max(0, Math.min(enginePlayer.duration, ms))
        wake()
    }
    function playbackAt(i) {
        if (i < 0 || i >= queue.length) return
        current = i
        problem = ""
        enginePlayer.source = queue[i]
        enginePlayer.play()
        wake()
    }
    function addFiles(files) {
        const held = queue.slice()
        let first = -1
        for (let original of files) {
            const value = String(original)
            if (!value.startsWith("file:")) continue
            let i = held.indexOf(value)
            if (i < 0 && held.length < 150) { held.push(value); i = held.length - 1 }
            if (i >= 0 && first < 0) first = i
        }
        queue = held
        if (first >= 0) playbackAt(first)
    }
    function full() {
        if (visibility === Window.FullScreen) showNormal(); else showFullScreen()
    }
    Timer { id: fade; interval: 2600; onTriggered: app.uiAwake = false }
    FileDialog {
        id: pick
        title: "打开本地视频"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["视频 (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts)", "所有文件 (*)"]
        onAccepted: app.addFiles(selectedFiles)
    }
    Shortcut { sequence: StandardKey.Open; onActivated: pick.open() }
    Shortcut { sequence: "Space"; onActivated: app.toggle() }
    Shortcut { sequence: "Left"; onActivated: app.seek(enginePlayer.position - 10000) }
    Shortcut { sequence: "Right"; onActivated: app.seek(enginePlayer.position + 10000) }
    Shortcut { sequence: "F"; onActivated: app.full() }
    Shortcut { sequence: "M"; onActivated: engineAudio.muted = !engineAudio.muted }
    Shortcut { sequence: "Escape"; enabled: app.visibility === Window.FullScreen; onActivated: app.showNormal() }
    Connections {
        target: enginePlayer
        function onErrorOccurred(error, errorString) {
            if (error !== MediaPlayer.NoError) app.problem = "无法播放：" + errorString
        }
        function onMediaStatusChanged() {
            if (enginePlayer.mediaStatus !== MediaPlayer.EndOfMedia) return
            if (app.repeat) { enginePlayer.position = 0; enginePlayer.play() }
            else app.playbackAt(app.current + 1)
        }
    }
    VideoOutput {
        id: picture
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectFit
        Component.onCompleted: enginePlayer.videoOutput = picture
    }
    DropArea { anchors.fill: parent; onDropped: function(drop) { if (drop.hasUrls) { app.addFiles(drop.urls); drop.acceptProposedAction() } } }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: app.wake()
        onClicked: app.wake()
        onDoubleClicked: if (app.hasMedia) app.full()
    }

    Column {
        anchors.centerIn: parent; spacing: 15
        visible: !app.hasMedia
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "PALMPLAY  /  QT"; color: "#bdaeff"; font.letterSpacing: 3; font.bold: true }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "想看的，直接播放。"; font.pixelSize: 39; font.bold: true; color: "#f3f0ff" }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "拖入视频，或从这台电脑选择。"; color: "#bcc1d4" }
        Button { anchors.horizontalCenter: parent.horizontalCenter; text: "打开视频"; highlighted: true; onClicked: pick.open() }
    }
    Rectangle {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 12
        z: 5
        radius: 9
        height: 29
        width: gestureLabel.implicitWidth + 20
        color: "#db293939"
        visible: gestureCamera.active || gestureCamera.status !== "手势关闭"
        Label { id: gestureLabel; anchors.centerIn: parent; text: gestureCamera.status; color: "#d6fff1" }
    }
    Rectangle {
        id: panel
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 12
        height: 82; radius: 13; color: "#e6232635"; border.color: "#46495d"
        visible: app.uiAwake || !app.playing || controlsHover.hovered
        HoverHandler { id: controlsHover }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 7; spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Label { text: app.format(enginePlayer.position); Layout.preferredWidth: 42 }
                Slider {
                    Layout.fillWidth: true
                    from: 0; to: Math.max(1, enginePlayer.duration)
                    value: enginePlayer.position; enabled: enginePlayer.seekable
                    onMoved: if (!pressed) app.seek(value)
                    onPressedChanged: if (!pressed) app.seek(value)
                    Accessible.name: "播放进度"
                }
                Label { text: app.format(enginePlayer.duration); Layout.preferredWidth: 42 }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 4
                ToolButton { text: "打开"; onClicked: pick.open() }
                ToolButton { text: "列表"; onClicked: app.showList = !app.showList }
                Item { Layout.fillWidth: true }
                ToolButton { text: "−10s"; enabled: enginePlayer.seekable; onClicked: app.seek(enginePlayer.position - 10000) }
                Button { text: app.playing ? "暂停" : "播放"; highlighted: true; onClicked: app.toggle() }
                ToolButton { text: "+10s"; enabled: enginePlayer.seekable; onClicked: app.seek(enginePlayer.position + 10000) }
                Item { Layout.fillWidth: true }
                ToolButton { text: engineAudio.muted ? "静音" : "音量"; onClicked: engineAudio.muted = !engineAudio.muted }
                Slider { Layout.preferredWidth: 65; from: 0; to: 1; value: engineAudio.volume; onMoved: engineAudio.volume = value; Accessible.name: "音量" }
                ToolButton { text: "更多"; onClicked: options.open() }
                ToolButton { text: "全屏"; onClicked: app.full() }
            }
        }
        Menu {
            id: options
            x: Math.max(6, panel.width - implicitWidth); y: -implicitHeight - 4
            MenuItem { text: "下一项"; enabled: app.current + 1 < app.queue.length; onTriggered: app.playbackAt(app.current + 1) }
            MenuItem { text: "单片循环"; checkable: true; checked: app.repeat; onToggled: app.repeat = checked }
            MenuItem { text: "原速"; onTriggered: enginePlayer.playbackRate = 1 }
            MenuItem { text: "1.25 倍速"; onTriggered: enginePlayer.playbackRate = 1.25 }
            MenuItem { text: "1.5 倍速"; onTriggered: enginePlayer.playbackRate = 1.5 }
            MenuItem { text: "2 倍速"; onTriggered: enginePlayer.playbackRate = 2 }
            MenuItem { text: "关闭内嵌字幕"; onTriggered: enginePlayer.activeSubtitleTrack = -1 }
        }
    }
    Rectangle {
        anchors.top: parent.top; anchors.right: parent.right; anchors.bottom: panel.top; anchors.margins: 12
        width: Math.min(290, app.width * .44); visible: app.showList
        color: "#ee222432"; border.color: "#484963"; radius: 12
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 10
            Label { text: "播放列表"; font.bold: true; font.pixelSize: 15 }
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: app.queue
                delegate: ItemDelegate {
                    required property int index
                    required property string modelData
                    width: ListView.view.width; highlighted: index === app.current
                    text: decodeURIComponent(modelData.split("/").pop())
                    onClicked: app.playbackAt(index)
                }
            }
        }
    }
    Rectangle {
        visible: app.problem.length > 0
        anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.topMargin: 15
        width: Math.min(parent.width - 30, 580); height: errorLine.implicitHeight + 16
        radius: 8; color: "#ce492938"
        Label { id: errorLine; anchors.fill: parent; anchors.margins: 8; text: app.problem; wrapMode: Text.Wrap; textFormat: Text.PlainText }
    }
}
