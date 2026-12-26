// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QPointer>
#include <QQuickFramebufferObject>
#include "player.h"

class Picture : public QQuickFramebufferObject
{
    Q_OBJECT
    Q_PROPERTY(Player *player READ player WRITE setPlayer NOTIFY playerChanged REQUIRED)
public:
    using QQuickFramebufferObject::QQuickFramebufferObject;
    Renderer *createRenderer() const override;
    Player *player() const { return m_player; }
    void setPlayer(Player *p);
Q_SIGNALS:
    void playerChanged();
private:
    QPointer<Player> m_player;
};
