// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "mpris.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QMetaClassInfo>

using namespace Qt::StringLiterals;
static const QString kde = u"/org/mpris/MediaPlayer2"_s;

QString MprisApp::name() const
{
    return QCoreApplication::translate("Main", "Media Player");
}

QString MprisApp::launcher() const
{
    return QCoreApplication::applicationName();
}

QStringList MprisApp::types() const
{
    // Same as in the player's .desktop.in
    return u"video/mp4 video/x-matroska video/webm video/quicktime video/x-msvideo video/mpeg video/ogg audio/mpeg audio/flac audio/ogg audio/mp4 audio/x-wav audio/wav audio/aac"_s.split(u' ');
}

void MprisApp::Quit()
{
    QCoreApplication::quit();
}

QString MprisPlayer::status() const
{
    return m_p->isPlaying() ? u"Playing"_s : m_p->hasFile() && m_p->error().isEmpty() ? u"Paused"_s : u"Stopped"_s;
}

QString MprisPlayer::recurrence() const
{
    return QStringList{u"None"_s, u"Playlist"_s, u"Track"_s}.at(m_p->recurrence());
}

void MprisPlayer::setRecurrence(const QString &how)
{
    m_p->setRecurrence(how == "Track"_L1 ? 2 : how == "Playlist"_L1 ? 1 : 0);
}

void MprisPlayer::setSpeed(double r)
{
    // In MPRIS a zero rate means pause
    if (r == 0)
        m_p->setPlaying(false);
    else
        m_p->setSpeed(r);
}

QDBusObjectPath MprisPlayer::track() const
{
    return QDBusObjectPath(m_p->hasFile() ? u"/org/levenos/player/track/%1"_s.arg(m_p->current()) : u"/org/mpris/MediaPlayer2/TrackList/NoTrack"_s);
}

QVariantMap MprisPlayer::details() const
{
    QVariantMap m{{u"mpris:trackid"_s, QVariant::fromValue(track())}};
    if (!m_p->hasFile())
        return m;
    m[u"xesam:title"_s] = m_p->label();
    m[u"xesam:url"_s] = m_p->address();
    if (m_p->len() > 0)
        m[u"mpris:length"_s] = qlonglong(m_p->len() * 1000);
    if (!m_p->artistName().isEmpty())
        m[u"xesam:artist"_s] = QStringList{m_p->artistName()};
    if (!m_p->album().isEmpty())
        m[u"xesam:album"_s] = m_p->album();
    if (!m_p->wrapper().isEmpty())
        m[u"mpris:artUrl"_s] = m_p->wrapper().toString(QUrl::FullyEncoded);
    return m;
}

void MprisPlayer::Seek(qlonglong offset)
{
    // Seeking past the end means next track
    if (m_p->len() > 0 && m_p->pos() + offset / 1000 > m_p->len())
        m_p->following();
    else
        m_p->offset(offset / 1000);
}

void MprisPlayer::SetPosition(const QDBusObjectPath &id, qlonglong us)
{
    // A late request for the previous track is discarded
    if (id == track() && us >= 0 && us / 1000 <= m_p->len())
        m_p->jump(us / 1000);
}

Mpris::Mpris(Player *p) : QObject(p)
{
    auto *app = new MprisApp(this, p);
    auto *isPlaying = new MprisPlayer(this, p);
    auto bus = QDBusConnection::sessionBus();
    const QString name = u"org.mpris.MediaPlayer2.leven_player"_s;
    // In MPRIS a second window gets its own name
    if (!bus.registerObject(kde, this) || !(bus.registerService(name) || bus.registerService(name + u".instance%1"_s.arg(QCoreApplication::applicationPid()))))
        qWarning("Cannot enable external control: %s", qPrintable(bus.lastError().message()));

    connect(p, &Player::playingChanged, this, [=, this] { report(isPlaying, {"PlaybackStatus"}); });
    const auto details = [=, this] { report(isPlaying, {"Metadata", "PlaybackStatus", "CanPlay", "CanPause", "CanSeek"}); };
    connect(p, &Player::fileChanged, this, details);
    connect(p, &Player::lengthChanged, this, details);
    connect(p, &Player::loudnessChanged, this, [=, this] { report(isPlaying, {"Volume"}); });
    connect(p, &Player::speedChanged, this, [=, this] { report(isPlaying, {"Rate"}); });
    connect(p, &Player::orderChanged, this, [=, this] { report(isPlaying, {"Shuffle", "LoopStatus", "CanGoNext", "CanGoPrevious"}); });
    connect(p, &Player::fullscreenChanged, this, [=, this] { report(app, {"Fullscreen"}); });
    connect(p, &Player::jumped, isPlaying, [isPlaying](qint64 ms) { Q_EMIT isPlaying->Seeked(ms * 1000); });
}

void Mpris::report(QDBusAbstractAdaptor *iface, const QList<const char *> &properties)
{
    QVariantMap changes;
    for (const char *v : properties)
        changes.insert(QString::fromLatin1(v), iface->property(v));
    const QMetaObject *m = iface->metaObject();
    auto z = QDBusMessage::createSignal(kde, u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
    z << QString::fromLatin1(m->classInfo(m->indexOfClassInfo("D-Bus Interface")).value()) << changes << QStringList();
    QDBusConnection::sessionBus().send(z);
}
