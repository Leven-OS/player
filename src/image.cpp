// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "image.h"
#include "player.h"
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <mpv/render_gl.h>

namespace {
class DrawingRenderer : public QQuickFramebufferObject::Renderer
{
public:
    explicit DrawingRenderer(Player *p) : m_player(p) {}
    ~DrawingRenderer() override
    {
        if (m_mpv)
            mpv_render_context_free(m_mpv);
    }
    QOpenGLFramebufferObject *createFramebufferObject(const QSize &extent) override
    {
        if (!m_mpv && !m_attempted)
            attach();
        return QQuickFramebufferObject::Renderer::createFramebufferObject(extent);
    }
    void render() override
    {
        QOpenGLFramebufferObject *fbo = framebufferObject();
        QQuickOpenGLUtils::resetOpenGLState();
        if (m_mpv) {
            mpv_opengl_fbo goal{.fbo = int(fbo->handle()), .w = fbo->width(), .h = fbo->height(), .internal_format = 0};
            int flipY = 0;
            // Do not wait for frame time, it would stall the whole window
            int waitSeconds = 0;
            mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &goal}, {MPV_RENDER_PARAM_FLIP_Y, &flipY}, {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &waitSeconds}, {}};
            mpv_render_context_render(m_mpv, params);
        } else {
            auto *gl = QOpenGLContext::currentContext()->functions();
            gl->glClearColor(0, 0, 0, 1);
            gl->glClear(GL_COLOR_BUFFER_BIT);
        }
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    void attach()
    {
        m_attempted = true;
        mpv_opengl_init_params gl{.get_proc_address = [](void *, const char *name) { return reinterpret_cast<void *>(QOpenGLContext::currentContext()->getProcAddress(name)); }, .get_proc_address_ctx = nullptr};
        auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                                        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
                                        // Hardware decoding needs to know the display being drawn on
                                        {wayland ? MPV_RENDER_PARAM_WL_DISPLAY : MPV_RENDER_PARAM_INVALID, wayland ? wayland->display() : nullptr},
                                        {}};
        if (const int error = mpv_render_context_create(&m_mpv, m_player->mpv(), params); error < 0) {
            qWarning("libmpv cannot draw: %s", mpv_error_string(error));
            m_mpv = nullptr;
        } else {
            // Called from the mpv thread; the player outlives the window, the QML item does not
            mpv_render_context_set_update_callback(m_mpv, [](void *p) { Q_EMIT static_cast<Player *>(p)->shot(); }, m_player);
        }
        QMetaObject::invokeMethod(m_player, &Player::imageReady, Qt::QueuedConnection);
    }

    Player *m_player;
    mpv_render_context *m_mpv = nullptr;
    bool m_attempted = false;
};
}

QQuickFramebufferObject::Renderer *Picture::createRenderer() const
{
    return new DrawingRenderer(m_player);
}

void Picture::setPlayer(Player *p)
{
    if (m_player == p)
        return;
    m_player = p;
    connect(p, &Player::shot, this, [this] { update(); }, Qt::QueuedConnection);
    Q_EMIT playerChanged();
}
