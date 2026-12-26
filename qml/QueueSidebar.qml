// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import PlayerApp.Core

SheetColor {
    id: sidebar
    signal closeAction()
    Item {
        id: head
        width: parent.width; height: Tokens.sizeToolbar
        TextLabel { anchors { left: parent.left; leftMargin: Tokens.space4; verticalCenter: parent.verticalCenter } styleName: "emphasis"; text: qsTr("Queue") }
        IconButton { anchors { right: parent.right; rightMargin: Tokens.space1 + 2; verticalCenter: parent.verticalCenter } character: "closeAction"; extent: 16; hintLabel: qsTr("Close the queue"); onTapped: sidebar.closeAction() }
    }
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: parent.bottom; margins: Tokens.space1 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: Player.queue
        currentIndex: Player.current
        highlightMoveDuration: Tokens.durationMedium
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.Center)
        delegate: Item {
            id: line
            required property string modelData
            required property int index
            readonly property bool ted: index === Player.current
            width: ListView.view.width; height: Tokens.sizeFileRow
            PushButton {
                anchors.fill: parent
                chosen: line.ted
                hintLabel: line.modelData
                Accessible.role: Accessible.ListItem
                Accessible.selected: chosen
                onTapped: Player.go_over(line.index)
                Character { id: marker; visible: line.ted && Player.error === ""; x: Tokens.space3; anchors.verticalCenter: parent.verticalCenter; name: Player.isPlaying ? "play" : "paused"; extent: 16; tint: Tokens.accent }
                TextLabel { visible: !marker.visible; x: Tokens.space1; width: Tokens.space6; horizontalAlignment: Text.AlignHCenter; anchors.verticalCenter: parent.verticalCenter; styleName: "male"; text: line.index + 1; font.features: ({ "tnum": 1 }) }
                TextLabel { anchors { left: parent.left; leftMargin: Tokens.sizeFileRow; right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } text: line.modelData; styleName: line.ted ? "emphasis" : "text"; elide: Text.ElideMiddle }
            }
        }
        Rectangle {
            parent: list
            visible: list.contentHeight > list.height + 1
            x: list.width - 3; width: 3; radius: 1.5
            y: list.visibleArea.yPosition * list.height; height: list.visibleArea.heightRatio * list.height
            color: Tokens.fieldMargin
        }
    }
}
