// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Design
import PlayerApp.Core

AppWindow {
    id: window
    title: Player.hasFile ? Player.label : qsTr("Media Player")
    defaults: Qt.size(1000, 660)
    minimumWidth: 640; minimumHeight: 420
    visible: true

    readonly property bool whole_word: visibility === Window.FullScreen
    property int beforeFull: Window.Windowed
    property bool queueOpened: false
    property bool activity: true
    // Controls give way to video but stay for music
    readonly property bool keepShown: !Player.isVideo || menu.visible || controls.isDragging || keyboardInside
    readonly property bool shown: Player.hasFile && (activity || keepShown)
    // A button has focus only when reached by Tab; Space then belongs to it
    readonly property bool keyboardInside: activeFocusItem instanceof PushButton

    function reveal() { activity = true; idleTime.restart() }
    function toggleFullscreen() {
        if (whole_word) visibility = beforeFull
        else { beforeFull = visibility; visibility = Window.FullScreen }
    }
    onWhole_wordChanged: { Player.wholeScreen = whole_word; reveal() }
    Component.onCompleted: { Indicator.track(window); idleTime.start() }
    Timer { id: idleTime; interval: 2000; onTriggered: window.activity = false }
    onKeepShownChanged: if (!keepShown) reveal()
    Binding { target: Indicator; property: "concealed"; value: Player.isVideo && !window.shown && window.active }
    Binding { target: Player; property: "coveredBelow"; value: window.shown && Player.isVideo ? (controls.height + 2 * Tokens.space2) / window.height : 0 }

    Connections {
        target: Indicator
        function onMotion() { window.reveal() }
    }
    Connections {
        target: Player
        function onResumed(ms) { alert.od = ms; gone.restart() }
        function onFileChanged() { if (Player.error !== "") window.reveal() }
        function onFullscreenChanged() { if (Player.wholeScreen !== window.whole_word) window.toggleFullscreen() }
        function onWindowWanted() { window.show(); window.raise(); window.requestActivate() }
    }

    function line(text, isChecked, action) { return { text: text, isChecked: isChecked, action: action } }
    // The menu cannot scroll, long track lists are split into pages
    function offerTracks(u, od) {
        const everything = []
        if (Player.subtitles.length > 0) {
            everything.push(line(qsTr("No subtitles"), !Player.subtitles.some(t => t.chosenCount), () => Player.pickSubtitles(0)))
            for (const t of Player.subtitles) everything.push(line(qsTr("Subtitles: %1").arg(t.text), t.chosenCount, () => Player.pickSubtitles(t.id)))
        }
        Player.sounds.forEach((z, i) => {
            const r = line(qsTr("Sound: %1").arg(z.text), z.chosenCount, () => Player.pickSound(z.id))
            r.separated = i === 0 && everything.length > 0
            everything.push(r)
        })
        const toPageTop = Math.max(4, Math.min(9, Math.floor((window.height - 150) / Tokens.sizeControl) - 1))
        const side = everything.slice(od, od + toPageTop)
        if (everything.length > toPageTop) side.push({ text: qsTr("More tracks…"), separated: true, action: () => offerTracks(u, od + toPageTop < everything.length ? od + toPageTop : 0) })
        menu.open_up(u, side)
    }
    function offerSpeed(u) {
        menu.open_up(u, [0.5, 0.75, 1, 1.25, 1.5, 1.75, 2].map(r => line(speed(r), Math.abs(Player.speed - r) < 0.01, () => Player.speed = r)))
    }
    function speed(r) { return r === 1 ? qsTr("Normal speed") : qsTr("%1×").arg(r.toLocaleString(Qt.locale(), "f", r * 10 % 1 ? 2 : r % 1 ? 1 : 0)) }
    function optionEntries(u) {
        return [
            { text: qsTr("Open…"), hotkey: qsTr("Ctrl+O"), action: () => selection.open() },
            { text: qsTr("Add subtitles…"), is_off: !Player.isVideo, action: () => subtitlePicker.open() },
            { text: qsTr("Playback speed…"), hotkey: Player.speed === 1 ? "" : speed(Player.speed), separated: true, action: () => offerSpeed(u) },
            { text: qsTr("Shuffle"), isChecked: Player.random, separated: true, action: () => Player.random = !Player.random },
            { text: qsTr("Repeat the queue"), isChecked: Player.recurrence === 1, action: () => Player.recurrence = Player.recurrence === 1 ? 0 : 1 },
            { text: qsTr("Repeat this file"), isChecked: Player.recurrence === 2, action: () => Player.recurrence = Player.recurrence === 2 ? 0 : 2 }
        ]
    }

    Shortcut { sequence: "Space"; enabled: !window.keyboardInside; onActivated: { Player.playPause(); window.reveal() } }
    Shortcut { sequence: "Left"; onActivated: { Player.offset(-5000); window.reveal() } }
    Shortcut { sequence: "Right"; onActivated: { Player.offset(5000); window.reveal() } }
    Shortcut { sequence: "Up"; onActivated: { Player.loudness += 5; window.reveal() } }
    Shortcut { sequence: "Down"; onActivated: { Player.loudness -= 5; window.reveal() } }
    Shortcut { sequence: "M"; onActivated: { Player.isMuted = !Player.isMuted; window.reveal() } }
    Shortcut { sequences: ["F", "F11"]; onActivated: window.toggleFullscreen() }
    Shortcut { sequence: "Ctrl+O"; onActivated: selection.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: window.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: window.close() }
    Shortcut { sequences: ["Menu", "Shift+F10"]; enabled: Player.hasFile; onActivated: window.optionsAt(controls) }
    Shortcut {
        sequence: "Esc"
        onActivated: {
            if (menu.visible) menu.closeUp()
            else if (window.keyboardInside) window.activeFocusItem.focus = false
            else if (window.whole_word) window.toggleFullscreen()
            else window.queueOpened = false
        }
    }
    function optionsAt(element) { menu.open_up(element, optionEntries(element)) }

    Picture { anchors.fill: parent; player: Player }
    Rectangle { anchors.fill: parent; visible: !Player.isVideo; color: Tokens.backdrop }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onDoubleClicked: u => { if (u.button === Qt.LeftButton && Player.isVideo) window.toggleFullscreen() }
        onClicked: u => {
            if (u.button !== Qt.RightButton || !Player.hasFile) return
            menu.entries = window.optionEntries(controls)
            menu.reveal(this, u.x, u.y, "")
        }
        onWheel: u => { if (Player.hasFile && u.angleDelta.y !== 0) { Player.loudness += u.angleDelta.y > 0 ? 5 : -5; window.reveal() } }
    }

    Music {
        visible: Player.hasFile && !Player.isVideo && Player.error === "" && !Player.loading
        anchors { left: parent.left; top: parent.top; right: window.queueOpened ? queue.left : parent.right; bottom: controls.top }
    }

    Column {
        x: Tokens.space5; y: Tokens.space5
        width: Math.min(parent.width - 2 * x, Tokens.sizeMenuWidth)
        spacing: Tokens.space4
        visible: !Player.hasFile || Player.error !== ""
        TextLabel { width: parent.width; wrapMode: Text.Wrap; text: Player.error !== "" ? Player.error : qsTr("Open a video or music, or drag it here.") }
        Row {
            spacing: Tokens.space2
            PushButton {
                visible: Player.error !== "" && Player.hasFollowing
                width: followingLabel.width + 2 * Tokens.space4; height: Tokens.sizeControl
                backdrop: Tokens.button
                hintLabel: qsTr("Play the next one")
                onTapped: Player.following()
                TextLabel { id: followingLabel; anchors.centerIn: parent; text: parent.parent.hintLabel }
            }
            PushButton {
                width: openLabel.width + 2 * Tokens.space4; height: Tokens.sizeControl
                main: !Player.hasFile; backdrop: Tokens.button
                hintLabel: Player.error !== "" ? qsTr("Open another file…") : qsTr("Open file…")
                onTapped: selection.open()
                TextLabel { id: openLabel; anchors.centerIn: parent; text: parent.parent.hintLabel; color: parent.parent.main ? Tokens.fillText : Tokens.text }
            }
        }
    }
    SheetColor {
        x: Tokens.space2; y: Tokens.space2; width: waitingLabel.width + 2 * Tokens.space4; height: Tokens.sizeControl
        visible: Player.loading && waiting.longWait
        TextLabel { id: waitingLabel; anchors.centerIn: parent; text: qsTr("Loading…") }
        Timer { id: waiting; property bool longWait: false; interval: 300; running: Player.loading; onRunningChanged: if (running) longWait = false; onTriggered: longWait = true }
    }

    // Brief resume notice with a way back to the start
    SheetColor {
        id: alert
        property real od: 0
        x: Tokens.space2; y: Tokens.space2
        width: fromLabel.width + fromBeginning.width + Tokens.space4 + Tokens.space3 + Tokens.space1; height: Tokens.sizeControl + 2 * Tokens.space1
        visible: gone.running && Player.error === "" && !Player.loading
        Timer { id: gone; interval: 8000 }
        TextLabel { id: fromLabel; x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Continuing from %1").arg(Player.time(alert.od, Player.len)); font.features: ({ "tnum": 1 }) }
        PushButton {
            id: fromBeginning
            anchors { right: parent.right; rightMargin: Tokens.space1; verticalCenter: parent.verticalCenter }
            width: beginningLabel.width + 2 * Tokens.space3; height: Tokens.sizeControl
            hintLabel: qsTr("Play from the start")
            onTapped: { Player.jump(0); gone.stop() }
            TextLabel { id: beginningLabel; anchors.centerIn: parent; styleName: "emphasis"; text: fromBeginning.hintLabel }
        }
    }

    QueueSidebar {
        id: queue
        anchors { right: parent.right; top: parent.top; bottom: controls.top; margins: Tokens.space2 }
        width: Tokens.sizeMenuWidth / 2
        visible: (window.shown && window.queueOpened) || opacity > 0; opacity: window.shown && window.queueOpened ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Tokens.durationSmall } }
        onCloseAction: window.queueOpened = false
    }
    Controls {
        id: controls
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Tokens.space2 }
        // Visible at once, else a click right after mouse movement falls through the controls
        visible: window.shown || opacity > 0; opacity: window.shown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Tokens.durationSmall } }
        wholeScreen: window.whole_word
        queueOpened: window.queueOpened
        offerOpened: menu.visible
        onQueueRef: window.queueOpened = !window.queueOpened
        onScreenRequested: window.toggleFullscreen()
        onTracks: u => window.offerTracks(u, 0)
        onMoreOptions: u => window.optionsAt(u)
    }

    DropArea {
        id: dropArea
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: u => { Player.open_up(u.urls); u.acceptProposedAction() }
        Rectangle { anchors.fill: parent; visible: dropArea.containsDrag; color: "transparent"; border { width: Tokens.focusWidth; color: Tokens.accent } }
    }
    ButtonMenu { id: menu }

    FileDialog {
        id: selection
        title: qsTr("Open a video or music")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Video and music") + " (" + Player.suffixes(1) + " " + Player.suffixes(2) + ")", qsTr("All files") + " (*)"]
        onAccepted: Player.open_up(selectedFiles)
    }
    FileDialog {
        id: subtitlePicker
        title: qsTr("Add subtitles")
        nameFilters: [qsTr("Subtitles") + " (" + Player.suffixes(3) + ")"]
        onAccepted: Player.open_up([selectedFile])
    }
}
