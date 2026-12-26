// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "mpris.h"
#include "image.h"
#include "player.h"
#include "launches.h"
#include "indicator.h"
#include "leven-player-core/src/lib.rs.h"
#include <clocale>

int main(int argc, char **argv)
{
    const auto preparation = [](QApplication &app, QQmlApplicationEngine &) {
        app.setApplicationVersion(QString::fromStdString(std::string(core::version())));
        // QApplication sets the locale decimal comma, libmpv refuses to run with it
        std::setlocale(LC_NUMERIC, "C");
        auto *player = new Player(&app);
        new Mpris(player);
        qmlRegisterSingletonInstance("PlayerApp.Core", 1, 0, "Player", player);
        qmlRegisterSingletonInstance("PlayerApp.Core", 1, 0, "Indicator", new Indicator(&app));
        qmlRegisterType<Picture>("PlayerApp.Core", 1, 0, "Picture");
        player->openArguments(app.arguments().mid(1));
    };
    // libmpv draws via OpenGL, so the whole window must too
    return runApp(argc, argv, "player", "PlayerApp", preparation, [] { QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL); });
}
