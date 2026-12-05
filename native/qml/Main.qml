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
    title: hasMedia ? app.fileLabel(enginePlayer.source) + " · PalmPlay" : "PalmPlay · Qt"
    color: "#080a11"
    Material.theme: Material.Dark
    Material.accent: "#bdaeff"
    property var queue: []
    readonly property int itemCount: queue.length
    Component.onCompleted: {
        if (startupFiles.length) app.addFiles(startupFiles)
        if (unavailableFiles.length)
            app.problem = "无法打开不存在或无法读取的文件：" + unavailableFiles.join("、")
    }
    property int current: -1
    property bool showList: false
    property bool returnToMaximized: false
    readonly property bool isFullScreen: visibility === Window.FullScreen
    readonly property bool compact: compactAt(width)
    property bool uiAwake: true
    property string problem: ""
    property bool playbackProblem: false
    onProblemChanged: if (!problem) playbackProblem = false
    property bool repeat: false
    // Keep settings reachable even when the Windows work area is short.
    component OptionMenu: Menu {
        required property var hostWindow
        popupType: Popup.Item
        cascade: !hostWindow.compact
        width: Math.min(300, hostWindow.width - 24)
        height: Math.min(implicitHeight, hostWindow.height - 24)
        margins: 8
    }
    property real loopA: -1
    property real loopB: -1
    property double sleepDeadline: 0
    property double sleepRemaining: 0
    readonly property bool playing: enginePlayer.playbackState === MediaPlayer.PlayingState
    readonly property bool hasMedia: enginePlayer.source.toString().length > 0
    onVisibilityChanged: if (app.visibility === Window.Minimized) gestureCamera.stop()
    function compactAt(logicalWidth) { return logicalWidth < 760 }
    function fileLabel(url) {
        const encoded = String(url).split("/").pop()
        // Keep filesystem names plain and tolerate a backend returning an unescaped percent.
        try { return decodeURIComponent(encoded) }
        catch (error) { return encoded }
    }
    function wake() { uiAwake = true; fade.restart() }
    function format(ms) {
        const seconds = Math.floor(Math.max(0, ms) / 1000)
        const tail = String(seconds % 60).padStart(2, "0")
        const minutes = Math.floor(seconds / 60)
        if (minutes < 60) return minutes + ":" + tail
        return Math.floor(minutes / 60) + ":" + String(minutes % 60).padStart(2, "0") + ":" + tail
    }
    function toggle() {
        if (!hasMedia) { pick.open(); return }
        if (enginePlayer.mediaStatus === MediaPlayer.InvalidMedia) { playbackAt(current); return }
        if (playing) {
            enginePlayer.pause()
        } else {
            if (enginePlayer.mediaStatus === MediaPlayer.EndOfMedia) enginePlayer.position = 0
            enginePlayer.play()
        }
        wake()
    }
    function loudness(delta) {
        engineAudio.muted = false
        engineAudio.volume = Math.max(0, Math.min(1, engineAudio.volume + delta))
        wake()
    }
    function seek(ms) {
        if (enginePlayer.seekable)
            enginePlayer.position = Math.max(0, Math.min(enginePlayer.duration, ms))
        wake()
    }
    function playbackAt(i) {
        if (i < 0 || i >= queue.length) return
        if (i === current && hasMedia) {
            if (enginePlayer.mediaStatus !== MediaPlayer.InvalidMedia) {
                enginePlayer.play()
                wake()
                return
            }
            // Retry a file that may have been restored or replaced.
            enginePlayer.source = ""
        }
        lifecycle.capture()
        current = i
        loopA = -1
        loopB = -1
        problem = ""
        enginePlayer.source = queue[i]
        enginePlayer.play()
        wake()
    }
    function replaceQueue(items) {
        const offset = Math.max(0, playlistView.contentY - playlistView.originY)
        queue = items
        // ListView updates the new model's geometry asynchronously.
        if (showList && offset > 0) {
            Qt.callLater(function() {
                playlistView.forceLayout()
                const limit = Math.max(0, playlistView.contentHeight - playlistView.height)
                playlistView.contentY = playlistView.originY + Math.min(offset, limit)
            })
        }
    }
    function addFiles(files, enqueueOnly) {
        const held = queue.slice()
        let first = -1
        for (let original of files) {
            const value = String(original)
            if (!value.startsWith("file:")) continue
            let i = held.indexOf(value)
            if (i < 0 && held.length < 150) { held.push(value); i = held.length - 1 }
            if (i >= 0 && first < 0) first = i
        }
        if (held.length !== queue.length) replaceQueue(held)
        if (first >= 0 && (!enqueueOnly || !hasMedia)) playbackAt(first)
    }
    function removeQueued(i) {
        if (i < 0 || i >= itemCount || i === current) return
        const next = queue.slice()
        next.splice(i, 1)
        if (i < current) current -= 1
        replaceQueue(next)
    }
    function clearQueued() {
        if (current < 0) { queue = []; return }
        queue = [queue[current]]
        current = 0
    }
    function loadExternalCaption(url) {
        if (!hasMedia) {
            problem = "请先打开视频，再拖入字幕。"
        } else if (localCaptions.load(url)) {
            enginePlayer.activeSubtitleTrack = -1
            localCaptions.update(enginePlayer.position)
            problem = ""
        } else {
            problem = "无法读取字幕。请试试 UTF-8 的 SRT 或 VTT。"
        }
    }
    function acceptFiles(files) {
        const movies = []
        const subs = []
        for (let file of files) {
            const url = String(file)
            if (!url.startsWith("file:")) continue
            if (/\.(srt|vtt)$/i.test(url)) subs.push(file)
            else movies.push(file)
        }
        if (movies.length) addFiles(movies)
        if (subs.length === 1 && movies.length <= 1) loadExternalCaption(subs[0])
        else if (subs.length) problem = "请把一份字幕拖到对应的视频上。"
        return movies.length > 0 || subs.length > 0
    }
    function leaveFullscreen() {
        if (returnToMaximized) showMaximized()
        else showNormal()
        wake()
    }
    function full() {
        if (visibility === Window.FullScreen) {
            leaveFullscreen()
        } else {
            returnToMaximized = visibility === Window.Maximized
            showFullScreen()
            wake()
        }
    }
    function markLoop() {
        if (!enginePlayer.seekable) return
        const here = enginePlayer.position
        if (loopA < 0 || loopB >= 0) {
            loopA = here
            loopB = -1
        } else if (here >= loopA + 350) {
            loopB = here
        } else {
            problem = "B 点至少要比 A 点晚 0.35 秒。"
            return
        }
        problem = ""
    }
    function setSleep(minutes) {
        sleepRemaining = minutes > 0 ? minutes * 60000 : 0
        sleepDeadline = sleepRemaining ? Date.now() + sleepRemaining : 0
        if (sleepDeadline) sleepCheck.restart()
        else sleepCheck.stop()
    }
    function checkSleep() {
        if (!sleepDeadline) return
        sleepRemaining = Math.max(0, sleepDeadline - Date.now())
        if (!sleepRemaining) {
            setSleep(0)
            enginePlayer.pause()
        }
    }
    Timer { id: sleepCheck; interval: 750; repeat: true; onTriggered: app.checkSleep() }
    Timer { id: fade; interval: 2600; onTriggered: app.uiAwake = false }
    FileDialog {
        id: pick
        title: "打开本地媒体"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["媒体 (*.mp4 *.mkv *.mov *.webm *.avi *.m4v *.ts *.mp3 *.m4a *.flac *.wav *.ogg *.opus *.aac)", "所有文件 (*)"]
        onAccepted: app.addFiles(selectedFiles)
    }
    FileDialog {
        id: append
        title: "加入播放列表"
        fileMode: FileDialog.OpenFiles
        nameFilters: pick.nameFilters
        onAccepted: app.addFiles(selectedFiles, true)
    }
    FileDialog {
        id: subtitles
        title: "加载本地字幕"
        nameFilters: ["字幕 (*.srt *.vtt)"]
        onAccepted: app.loadExternalCaption(selectedFile)
    }
    Shortcut { sequence: StandardKey.Open; onActivated: pick.open() }
    Shortcut { sequence: "Space"; onActivated: app.toggle() }
    Shortcut { sequence: "Left"; onActivated: app.seek(enginePlayer.position - 10000) }
    Shortcut { sequence: "Right"; onActivated: app.seek(enginePlayer.position + 10000) }
    Shortcut { sequence: "F"; onActivated: app.full() }
    Shortcut { sequence: "Up"; onActivated: app.loudness(0.05) }
    Shortcut { sequence: "Down"; onActivated: app.loudness(-0.05) }
    Shortcut { sequence: "Ctrl+Left"; enabled: app.current > 0; onActivated: app.playbackAt(app.current - 1) }
    Shortcut { sequence: "Ctrl+Right"; enabled: app.current + 1 < app.itemCount; onActivated: app.playbackAt(app.current + 1) }
    Shortcut { sequence: "Home"; onActivated: if (app.hasMedia) app.seek(0) }
    Shortcut { sequence: "M"; onActivated: { engineAudio.muted = !engineAudio.muted; app.wake() } }
    Shortcut { sequence: "Ctrl+Shift+O"; enabled: app.hasMedia; onActivated: subtitles.open() }
    Shortcut { sequence: "Ctrl+Shift+G"; onActivated: { gestureCamera.toggle(); app.wake() } }
    Shortcut { sequence: "Ctrl+Comma"; onActivated: { app.wake(); options.open() } }
    Shortcut { sequence: "Ctrl+L"; onActivated: { app.showList = !app.showList; app.wake() } }
    Shortcut { sequence: "Escape"; enabled: app.visibility === Window.FullScreen; onActivated: app.leaveFullscreen() }
    Connections {
        target: enginePlayer
        function onErrorOccurred(error, errorString) {
            if (error !== MediaPlayer.NoError) {
                app.problem = "无法播放：" + app.fileLabel(enginePlayer.source) + "\n" + errorString
                app.playbackProblem = true
                app.wake()
            }
        }
        function onPositionChanged() {
            if (app.loopB >= 0 && enginePlayer.position >= app.loopB &&
                    enginePlayer.playbackState === MediaPlayer.PlayingState) enginePlayer.position = app.loopA
        }
        function onMediaStatusChanged() {
            if (enginePlayer.mediaStatus !== MediaPlayer.EndOfMedia) return
            if (app.loopB >= 0) { enginePlayer.position = app.loopA; enginePlayer.play() }
            else if (app.repeat) { enginePlayer.position = 0; enginePlayer.play() }
            else if (lifecycle.autoAdvance) app.playbackAt(app.current + 1)
        }
    }
    VideoOutput {
        id: picture
        objectName: "videoSurface"
        anchors.fill: parent
        clip: true
        fillMode: lifecycle.cropVideo ? VideoOutput.PreserveAspectCrop : VideoOutput.PreserveAspectFit
        Component.onCompleted: enginePlayer.videoOutput = picture
    }
    DropArea { anchors.fill: parent; onDropped: function(drop) { if (drop.hasUrls && app.acceptFiles(drop.urls)) drop.acceptProposedAction() } }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onPositionChanged: app.wake()
        onClicked: app.wake()
        onDoubleClicked: if (app.hasMedia) app.full()
        cursorShape: app.isFullScreen && !panel.visible && !app.showList
                     ? Qt.BlankCursor : Qt.ArrowCursor
    }

    Column {
        anchors.centerIn: parent
        spacing: 9
        visible: app.hasMedia && enginePlayer.hasAudio && !enginePlayer.hasVideo
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: app.playing ? "正在播放音频" : "音频"
            color: "#bdaeff"
        }
        Label {
            width: Math.min(app.width - 64, 540)
            text: app.fileLabel(enginePlayer.source)
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            font.pixelSize: 23
            color: "#f3f0ff"
        }
    }
    Column {
        anchors.centerIn: parent; spacing: 15
        visible: !app.hasMedia
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "PALMPLAY  /  QT"; color: "#bdaeff"; font.letterSpacing: 3; font.bold: true }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "想看的，直接播放。"; font.pixelSize: 39; font.bold: true; color: "#f3f0ff" }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: "拖入视频，或从这台电脑选择。"; color: "#bcc1d4" }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8
            Button { text: "打开视频"; highlighted: true; onClicked: pick.open() }
            Button {
                objectName: "playBundledSample"
                text: "试播示例"
                visible: bundledSample.toString().length > 0
                onClicked: app.addFiles([bundledSample])
            }
        }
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
    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: panel.visible ? panel.top : parent.bottom
        anchors.bottomMargin: 16
        width: Math.min(implicitWidth + 18, app.width - 28)
        padding: 6
        color: "white"
        font.pixelSize: Math.max(15, Math.min(29, app.width / 41))
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: localCaptions.text
        visible: text.length > 0
        background: Rectangle { color: "#c8080911"; radius: 7 }
    }
    Rectangle {
        id: panel
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 12
        // Platform themes and text scaling can increase native control heights.
        height: Math.ceil(controlsLayout.implicitHeight) + 14
        radius: 13; color: "#e6232635"; border.color: "#46495d"
        visible: lifecycle.keepControlsVisible || app.uiAwake || !app.playing
                 || controlsHover.hovered || options.visible || app.showList
        HoverHandler { id: controlsHover }
        ColumnLayout {
            id: controlsLayout
            anchors.fill: parent; anchors.margins: 7; spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Label { text: app.format(seekBar.pressed ? seekBar.value : enginePlayer.position); Layout.preferredWidth: implicitWidth + 4 }
                Slider {
                    id: seekBar
                    Layout.fillWidth: true
                    from: 0; to: Math.max(1, enginePlayer.duration)
                    enabled: enginePlayer.seekable
                    property bool dragging: false
                    Binding {
                        target: seekBar; property: "value"
                        value: enginePlayer.position
                        when: !seekBar.dragging
                        restoreMode: Binding.RestoreNone
                    }
                    onMoved: if (!dragging) app.seek(value)
                    onPressedChanged: {
                        if (pressed) dragging = true
                        else if (dragging) {
                            app.seek(value)
                            dragging = false
                        }
                    }
                    Accessible.name: "播放进度"
                }
                Label { text: app.format(enginePlayer.duration); Layout.preferredWidth: implicitWidth + 4 }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 4
                ToolButton { text: "打开"; onClicked: pick.open() }
                ToolButton { text: "列表"; onClicked: app.showList = !app.showList }
                Item { Layout.fillWidth: true }
                ToolButton { visible: !app.compact; text: "−10s"; enabled: enginePlayer.seekable; onClicked: app.seek(enginePlayer.position - 10000) }
                Button { text: app.playing ? "暂停" : "播放"; highlighted: true; onClicked: app.toggle() }
                ToolButton { visible: !app.compact; text: "+10s"; enabled: enginePlayer.seekable; onClicked: app.seek(enginePlayer.position + 10000) }
                Item { Layout.fillWidth: true }
                ToolButton { text: engineAudio.muted ? "静音" : "音量"; onClicked: engineAudio.muted = !engineAudio.muted }
                Slider {
                    Layout.preferredWidth: app.compact ? 54 : 85
                    from: 0
                    to: 1
                    value: engineAudio.volume
                    Accessible.name: "音量"
                    onMoved: {
                        engineAudio.volume = value
                        engineAudio.muted = false
                    }
                }
                ToolButton {
                    objectName: "gestureSwitch"
                    text: gestureCamera.active ? (gestureCamera.practice ? "练习" : "手势开") : "手势"
                    Accessible.name: "切换摄像头手势"
                    ToolTip.visible: hovered
                    ToolTip.text: "切换摄像头手势 (Ctrl+Shift+G)"
                    onClicked: gestureCamera.toggle()
                }
                ToolButton { text: "更多"; onClicked: options.open() }
                ToolButton {
                    objectName: "fullscreenButton"
                    text: app.isFullScreen ? "退出全屏" : "全屏"
                    onClicked: app.full()
                }
            }
        }
        OptionMenu {
            hostWindow: app
            id: options
            objectName: "playbackOptions"
            x: Math.max(0, panel.width - width)
            y: -height - 4
            OptionMenu {
                hostWindow: app
                title: "播放"
                objectName: "transportOptions"
                MenuItem { text: "上一项"; enabled: app.current > 0; onTriggered: app.playbackAt(app.current - 1) }
                MenuItem { text: "下一项"; enabled: app.current + 1 < app.queue.length; onTriggered: app.playbackAt(app.current + 1) }
                MenuItem {
                    visible: app.compact
                    height: visible ? implicitHeight : 0
                    text: "后退 10 秒"
                    enabled: enginePlayer.seekable
                    onTriggered: app.seek(enginePlayer.position - 10000)
                }
                MenuItem {
                    visible: app.compact
                    height: visible ? implicitHeight : 0
                    text: "快进 10 秒"
                    enabled: enginePlayer.seekable
                    onTriggered: app.seek(enginePlayer.position + 10000)
                }
                MenuItem {
                    text: "自动播放下一项"
                    checkable: true
                    checked: lifecycle.autoAdvance
                    onTriggered: lifecycle.autoAdvance = checked
                }
                MenuItem { text: "断点续播"; checkable: true; checked: lifecycle.resumeEnabled; onToggled: lifecycle.resumeEnabled = checked }
                OptionMenu {
                    hostWindow: app
                    title: "循环"
                    MenuItem {
                        text: app.loopB >= 0 ? "重设 A/B" : app.loopA >= 0 ? "设置 B 点" : "设置 A 点"
                        enabled: enginePlayer.seekable
                        onTriggered: app.markLoop()
                    }
                    MenuItem { text: "取消 A/B 循环"; enabled: app.loopA >= 0; onTriggered: { app.loopA = -1; app.loopB = -1 } }
                    MenuItem { text: "单片循环"; checkable: true; checked: app.repeat; onToggled: app.repeat = checked }
                }
            }
            OptionMenu {
                hostWindow: app
                title: "画面"
                objectName: "pictureOptions"
                MenuItem {
                    text: "画面： " + lifecycle.videoDetails
                    visible: lifecycle.videoDetails.length > 0
                    height: visible ? implicitHeight : 0
                    enabled: false
                }
                MenuItem {
                    text: "填满画面（裁剪边缘）"
                    checkable: true
                    checked: lifecycle.cropVideo
                    onTriggered: lifecycle.cropVideo = checked
                }
                MenuItem {
                    text: "始终显示控制栏"
                    checkable: true
                    checked: lifecycle.keepControlsVisible
                    onTriggered: lifecycle.keepControlsVisible = checked
                }
                MenuItem {
                    text: "兼容模式：仅软件解码" +
                          (lifecycle.softwareDecoding !== lifecycle.softwareDecodingAtLaunch ? "（重启生效）" : "")
                    checkable: true
                    checked: lifecycle.softwareDecoding
                    onTriggered: {
                        lifecycle.softwareDecoding = checked
                        app.problem = "解码偏好已保存，重启 PalmPlay 后生效。"
                    }
                }
            }
            OptionMenu {
                hostWindow: app
                id: speedMenu
                title: "倍速 · " + enginePlayer.playbackRate + "×"
                Instantiator {
                    model: [0.5, 0.75, 1, 1.25, 1.5, 1.75, 2]
                    delegate: MenuItem {
                        required property real modelData
                        text: modelData === 1 ? "原速" : modelData + "×"
                        checkable: true
                        checked: enginePlayer.playbackRate === modelData
                        onTriggered: enginePlayer.playbackRate = modelData
                    }
                    onObjectAdded: (index, item) => speedMenu.insertItem(index, item)
                    onObjectRemoved: (index, item) => speedMenu.removeItem(item)
                }
            }
            OptionMenu {
                hostWindow: app
                title: "字幕"
                MenuItem { text: "加载本地字幕"; enabled: app.hasMedia; onTriggered: subtitles.open() }
                OptionMenu {
                    hostWindow: app
                    id: embeddedMenu
                    title: "内嵌字幕"
                    enabled: enginePlayer.subtitleTracks.length > 0
                    Instantiator {
                        model: lifecycle.subtitleLabels
                        delegate: MenuItem {
                            required property int index
                            required property string modelData
                            text: modelData
                            checkable: true
                            checked: enginePlayer.activeSubtitleTrack === index
                            onTriggered: { localCaptions.reset(); enginePlayer.activeSubtitleTrack = index }
                        }
                        onObjectAdded: (index, item) => embeddedMenu.insertItem(index, item)
                        onObjectRemoved: (index, item) => embeddedMenu.removeItem(item)
                    }
                }
                OptionMenu {
                    hostWindow: app
                    title: localCaptions.label.length ? "外挂字幕同步 · " + localCaptions.label.slice(0, 32) : "外挂字幕同步"
                    enabled: localCaptions.label.length > 0
                    MenuItem { text: "提前 0.5 秒"; onTriggered: localCaptions.delay -= 500 }
                    MenuItem { text: "延后 0.5 秒"; onTriggered: localCaptions.delay += 500 }
                    MenuItem { text: "归零（当前 " + (localCaptions.delay/1000).toFixed(1) + " 秒）"; onTriggered: localCaptions.delay = 0 }
                }
                MenuItem {
                    text: "关闭字幕"
                    enabled: localCaptions.label.length > 0 || enginePlayer.activeSubtitleTrack >= 0
                    onTriggered: { localCaptions.reset(); enginePlayer.activeSubtitleTrack = -1 }
                }
            }
            OptionMenu {
                hostWindow: app
                id: audioMenu
                title: "音轨"
                enabled: lifecycle.audioLabels.length > 0
                MenuItem {
                    text: "关闭音轨"
                    checkable: true
                    checked: enginePlayer.activeAudioTrack < 0
                    onTriggered: enginePlayer.activeAudioTrack = -1
                }
                Instantiator {
                    model: lifecycle.audioLabels
                    delegate: MenuItem {
                        required property int index
                        required property string modelData
                        text: modelData
                        checkable: true
                        checked: enginePlayer.activeAudioTrack === index
                        onTriggered: enginePlayer.activeAudioTrack = index
                    }
                    onObjectAdded: (index, item) => audioMenu.insertItem(index + 1, item)
                    onObjectRemoved: (index, item) => audioMenu.removeItem(item)
                }
            }
            OptionMenu {
                hostWindow: app
                title: "手势"
                MenuItem {
                    objectName: "gesturePractice"
                    text: "练习模式（只识别，不控制）"
                    checkable: true
                    checked: gestureCamera.practice
                    onTriggered: gestureCamera.practice = checked
                }
                MenuSeparator {}
                MenuItem { text: "张掌停留时间"; enabled: false }
                MenuItem { text: "快 · 0.35 秒"; checkable: true; checked: gestureCamera.holdMs === 350; onTriggered: gestureCamera.holdMs = 350 }
                MenuItem { text: "标准 · 0.55 秒"; checkable: true; checked: gestureCamera.holdMs === 550; onTriggered: gestureCamera.holdMs = 550 }
                MenuItem { text: "稳 · 0.85 秒"; checkable: true; checked: gestureCamera.holdMs === 850; onTriggered: gestureCamera.holdMs = 850 }
            }
            OptionMenu {
                hostWindow: app
                title: app.sleepDeadline ? "定时暂停 · " + app.format(app.sleepRemaining) : "定时暂停"
                MenuItem { text: "取消"; onTriggered: app.setSleep(0) }
                MenuItem { text: "15 分钟"; onTriggered: app.setSleep(15) }
                MenuItem { text: "30 分钟"; onTriggered: app.setSleep(30) }
                MenuItem { text: "60 分钟"; onTriggered: app.setSleep(60) }
            }
        }
    }
    Rectangle {
        anchors.top: parent.top; anchors.right: parent.right; anchors.bottom: panel.top; anchors.margins: 12
        width: Math.min(290, app.width * .44); visible: app.showList
        color: "#ee222432"; border.color: "#484963"; radius: 12
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 10
            RowLayout {
                Layout.fillWidth: true
                Label { Layout.fillWidth: true; text: "播放列表"; font.bold: true; font.pixelSize: 15 }
                ToolButton { text: "添加"; onClicked: append.open() }
                ToolButton { text: "清空其余"; enabled: app.itemCount > 1; onClicked: app.clearQueued() }
            }
            ListView {
                id: playlistView
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: app.queue
                delegate: RowLayout {
                    id: entry
                    required property int index
                    required property string modelData
                    width: ListView.view.width
                    spacing: 0
                    ItemDelegate {
                        Layout.fillWidth: true
                        highlighted: entry.index === app.current
                        contentItem: Label {
                            text: app.fileLabel(entry.modelData)
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: app.playbackAt(entry.index)
                    }
                    ToolButton {
                        text: "×"
                        Accessible.name: "从播放列表移除"
                        enabled: entry.index !== app.current
                        ToolTip.visible: hovered
                        ToolTip.text: "从播放列表移除"
                        onClicked: app.removeQueued(entry.index)
                    }
                }
            }
        }
    }
    Rectangle {
        z: 6
        visible: app.problem.length > 0
        anchors.horizontalCenter: parent.horizontalCenter; anchors.top: parent.top; anchors.topMargin: 15
        width: Math.min(parent.width - 30, 580); height: Math.max(48, errorLine.implicitHeight + 16)
        radius: 8; color: "#ce492938"
        Label {
            id: errorLine
            anchors.left: parent.left
            anchors.right: messageActions.left
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: 8
            text: app.problem
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        Row {
            id: messageActions
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            ToolButton {
                text: "重试"
                visible: app.playbackProblem && app.current >= 0
                onClicked: app.playbackAt(app.current)
            }
            ToolButton {
                objectName: "playbackCompatibilityHint"
                text: "试用软解"
                visible: app.playbackProblem && !lifecycle.softwareDecodingAtLaunch
                onClicked: {
                    lifecycle.softwareDecoding = true
                    app.playbackProblem = false
                    app.problem = "已选择软件解码。重启 PalmPlay 后重试；损坏的文件仍可能无法播放。"
                }
            }
            ToolButton {
                text: "×"
                Accessible.name: "关闭提示"
                onClicked: app.problem = ""
            }
        }
    }
}
