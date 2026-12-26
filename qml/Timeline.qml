// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import PlayerApp.Core

Item {
    id: axis
    readonly property bool isDragging: keystroke.active
    height: Tokens.sizeControl
    TextLabel {
        id: elapsed
        anchors { left: parent.left; leftMargin: Tokens.space1; verticalCenter: parent.verticalCenter }
        text: Player.time(Player.pos, Player.len); font.features: ({ "tnum": 1 })
    }
    TextLabel {
        id: total
        anchors { right: parent.right; rightMargin: Tokens.space1; verticalCenter: parent.verticalCenter }
        text: Player.time(Player.len, Player.len); color: Tokens.text2; font.features: ({ "tnum": 1 })
    }
    SliderBar {
        id: sliderBar
        anchors { left: elapsed.right; right: total.left; leftMargin: Tokens.space2; rightMargin: Tokens.space2 }
        hintLabel: qsTr("Position")
        withoutDefault: true
        enabled: Player.len > 0
        most: Math.max(1, Player.len); value: Math.min(most, Player.pos)
        onChange: h => Player.jump(h)
        HoverHandler { id: above }
        PointHandler { id: keystroke; acceptedButtons: Qt.LeftButton }
    }
    Rectangle {
        // Same conversion as the slider: end positions are half a handle from the edge
        readonly property real ratio: Math.max(0, Math.min(1, (above.point.position.x - Tokens.sizeWindowButton / 2) / (sliderBar.width - Tokens.sizeWindowButton)))
        visible: above.hovered && sliderBar.enabled
        x: Math.max(0, Math.min(axis.width - width, sliderBar.x + above.point.position.x - width / 2)); y: -height
        width: time.width + 2 * Tokens.space2; height: time.height + 2 * Tokens.space1
        radius: Tokens.radiusS; color: Tokens.raised
        TextLabel { id: time; anchors.centerIn: parent; styleName: "male"; color: Tokens.text; text: Player.time(parent.ratio * Player.len, Player.len); font.features: ({ "tnum": 1 }) }
    }
}
