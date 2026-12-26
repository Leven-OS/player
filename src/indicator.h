// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>

// Real mouse movement over the window and cursor hiding
class Indicator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool concealed READ concealed WRITE setHidden NOTIFY changed)
public:
    using QObject::QObject;
    ~Indicator() override { setHidden(false); }
    Q_INVOKABLE void track(QQuickWindow *window) { window->installEventFilter(this); }
    bool concealed() const { return m_concealed; }
    void setHidden(bool yes)
    {
        if (yes == m_concealed)
            return;
        m_concealed = yes;
        if (yes)
            QGuiApplication::setOverrideCursor(Qt::BlankCursor);
        else
            QGuiApplication::restoreOverrideCursor();
        Q_EMIT changed();
    }
Q_SIGNALS:
    void motion();
    void changed();
protected:
    bool eventFilter(QObject *, QEvent *u) override
    {
        if (u->type() == QEvent::MouseMove || u->type() == QEvent::MouseButtonPress) {
            // The window sometimes resends the same position, that is not movement
            const QPointF kde = static_cast<QMouseEvent *>(u)->globalPosition();
            if (kde != m_historyPos || u->type() == QEvent::MouseButtonPress)
                Q_EMIT motion();
            m_historyPos = kde;
        }
        return false;
    }
private:
    QPointF m_historyPos;
    bool m_concealed = false;
};
