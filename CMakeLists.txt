# SPDX-FileCopyrightText: 2026 Project authors
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
project(player VERSION 26.12.9 LANGUAGES C CXX)
if(PROJECT_IS_TOP_LEVEL)
    set(PLATFORM_CASTI "")
    include(cmake/parts.cmake)
    parts(platform design)
    enable_testing()
endif()

# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(PkgConfig REQUIRED)
pkg_check_modules(mpv REQUIRED IMPORTED_TARGET mpv)
apps(player PlayerApp
    FILES src/main.cpp src/player.cpp src/player.h src/image.cpp src/image.h src/mpris.cpp src/mpris.h src/indicator.h
    QML qml/Main.qml qml/Controls.qml qml/Timeline.qml qml/Music.qml qml/QueueSidebar.qml qml/ButtonMenu.qml qml/SheetColor.qml
    LIBRARIES PkgConfig::mpv)
