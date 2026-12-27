// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import PlayerApp.Core

SheetColor {
    id: controls
    property bool wholeScreen: false
    property bool queueOpened: false
    // A tooltip would cover the menu
    property bool offerOpened: false
    readonly property bool isDragging: axis.isDragging || loudnessPress.active
    readonly property bool narrow: width < 760
    signal queueRef()
    signal screenRequested()
    signal tracks(Item u)
    signal moreOptions(Item u)
    height: axis.height + Tokens.sizeToolbar + Tokens.space1

    Timeline { id: axis; anchors { left: parent.left; right: parent.right; top: parent.top; margins: Tokens.space1; leftMargin: Tokens.space3; rightMargin: Tokens.space3 } }
    Item {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Tokens.space2; rightMargin: Tokens.space2 }
        height: Tokens.sizeToolbar
        Column {
            anchors { left: parent.left; leftMargin: Tokens.space2; right: playback.left; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
            TextLabel { width: parent.width; styleName: "emphasis"; text: Player.label; elide: Text.ElideRight }
            TextLabel {
                width: parent.width; styleName: "male"; elide: Text.ElideRight; visible: text !== ""
                text: Player.artistName && !Player.isVideo ? Player.artistName : Player.queue.length > 1 ? qsTr("%1 of %2").arg(Player.current + 1).arg(Player.queue.length) : ""
            }
        }
        Row {
            id: playback
            anchors.centerIn: parent
            spacing: Tokens.space1
            IconButton { anchors.verticalCenter: parent.verticalCenter; character: "previous"; hintLabel: qsTr("Previous"); enabled: Player.hasPrevious || Player.pos > 0; onTapped: Player.previous() }
            IconButton {
                width: Tokens.sizeMenuRow; height: width
                main: true; tint: Tokens.fillText; extent: Tokens.iconGlyph
                enabled: Player.error === ""
                character: Player.isPlaying ? "paused" : "play"; hintLabel: Player.isPlaying ? qsTr("Pause") : qsTr("Play")
                onTapped: Player.playPause()
            }
            IconButton { anchors.verticalCenter: parent.verticalCenter; character: "followingSong"; hintLabel: qsTr("Next"); enabled: Player.hasFollowing; onTapped: Player.following() }
        }
        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            IconButton {
                character: Player.isMuted || Player.loudness === 0 ? "soundOff" : Player.loudness < 50 ? "quieterSound" : "sound"
                hintLabel: Player.isMuted ? qsTr("Unmute") : qsTr("Mute")
                onTapped: Player.isMuted = !Player.isMuted
                onWheelTurn: o => Player.loudness += 5 * o
            }
            SliderBar {
                visible: !controls.narrow
                width: Tokens.sizeMenuTile + Tokens.space4
                hintLabel: qsTr("Volume"); withoutDefault: true; step: 1
                value: Player.isMuted ? 0 : Player.loudness
                onChange: h => Player.loudness = h
                PointHandler { id: loudnessPress; acceptedButtons: Qt.LeftButton }
                WheelHandler { onWheel: u => Player.loudness += u.angleDelta.y > 0 ? 5 : -5 }
            }
            Item { width: Tokens.space2; height: 1 }
            IconButton { id: subtitles; tooltip: !controls.offerOpened; character: "subtitles"; hintLabel: qsTr("Subtitles and sound"); enabled: Player.subtitles.length > 0 || Player.sounds.length > 1; onTapped: controls.tracks(subtitles) }
            IconButton { character: "list"; hintLabel: qsTr("Queue"); chosen: controls.queueOpened; onTapped: controls.queueRef() }
            IconButton { id: options; tooltip: !controls.offerOpened; character: "following"; hintLabel: qsTr("More"); onTapped: controls.moreOptions(options) }
            IconButton { character: controls.wholeScreen ? "shrinkScreen" : "wholeScreen"; hintLabel: controls.wholeScreen ? qsTr("Exit full screen") : qsTr("Full screen"); onTapped: controls.screenRequested() }
        }
    }
}
