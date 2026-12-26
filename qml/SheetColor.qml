// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

Rectangle {
    default property alias innerContent: body.data
    radius: Tokens.radiusL
    color: Tokens.panel
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: {} }
    Item { id: body; anchors.fill: parent }
}
