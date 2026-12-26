// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import PlayerApp.Core

Item {
    id: music
    readonly property bool hasCoverArt: wrapper.status === Image.Ready
    readonly property int side: Math.max(0, Math.min(height - 2 * Tokens.space6, width * 0.45, Tokens.sizeMenuWidth))
    Image {
        id: wrapper
        x: Tokens.space6; anchors.verticalCenter: parent.verticalCenter
        width: music.side; height: width
        source: Player.wrapper
        asynchronous: true; cache: false; mipmap: true
        sourceSize: Qt.size(2 * Tokens.sizeMenuWidth, 2 * Tokens.sizeMenuWidth)
        fillMode: Image.PreserveAspectFit; horizontalAlignment: Image.AlignLeft
        Accessible.role: Accessible.Graphic
        Accessible.name: qsTr("Album cover")
        Rectangle { visible: music.hasCoverArt; width: wrapper.paintedWidth; height: wrapper.paintedHeight; y: (wrapper.height - height) / 2; color: "transparent" }
    }
    Column {
        anchors { left: parent.left; leftMargin: music.hasCoverArt ? wrapper.x + wrapper.paintedWidth + Tokens.space6 : Tokens.space6; right: parent.right; rightMargin: Tokens.space6; verticalCenter: parent.verticalCenter }
        spacing: Tokens.space1
        TextLabel { width: parent.width; text: Player.label; font { pixelSize: Tokens.fontLarge; weight: Tokens.weightLarge } wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight; bottomPadding: Tokens.space1 }
        TextLabel { width: parent.width; visible: text !== ""; text: Player.artistName; font.pixelSize: Tokens.fontHeading; elide: Text.ElideRight }
        TextLabel { width: parent.width; visible: text !== ""; text: Player.album; color: Tokens.text2; elide: Text.ElideRight }
    }
}
