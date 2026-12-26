// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

PopupMenu {
    id: menu
    property Item u: null
    breadth: Tokens.sizePreviewWidth + Tokens.space6 * 2
    function open_up(button, list) {
        entries = list
        u = button
        place()
    }
    function place() {
        const card = children[1]
        if (u) reveal(u, u.width - breadth, -card.height - Tokens.space2, "")
    }
    onVisibleChanged: if (!visible) u = null
    // Qt computes the card height only just before rendering
    Connections { target: menu.children[1]; function onHeightChanged() { if (menu.visible) menu.place() } }
}
