// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "player.h"
#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>

class MprisApp : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes)
    Q_PROPERTY(bool CanRaise READ yes)
    Q_PROPERTY(bool HasTrackList READ ne)
    Q_PROPERTY(bool CanSetFullscreen READ yes)
    Q_PROPERTY(bool Fullscreen READ wholeScreen WRITE setFullscreen)
    Q_PROPERTY(QString Identity READ name)
    Q_PROPERTY(QString DesktopEntry READ launcher)
    Q_PROPERTY(QStringList SupportedUriSchemes READ schemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ types)
public:
    MprisApp(QObject *goal, Player *p) : QDBusAbstractAdaptor(goal), m_p(p) {}
    bool yes() const { return true; }
    bool ne() const { return false; }
    bool wholeScreen() const { return m_p->property("wholeScreen").toBool(); }
    void setFullscreen(bool a) { m_p->setProperty("wholeScreen", a); }
    QString name() const;
    QString launcher() const;
    QStringList schemes() const { return {QStringLiteral("file"), QStringLiteral("http"), QStringLiteral("https")}; }
    QStringList types() const;
public Q_SLOTS:
    void Raise() { Q_EMIT m_p->windowWanted(); }
    void Quit();
private:
    Player *m_p;
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(QString LoopStatus READ recurrence WRITE setRecurrence)
    Q_PROPERTY(double Rate READ speed WRITE setSpeed)
    Q_PROPERTY(bool Shuffle READ random WRITE setRandom)
    Q_PROPERTY(QVariantMap Metadata READ details)
    Q_PROPERTY(double Volume READ loudness WRITE setLoudness)
    Q_PROPERTY(qlonglong Position READ pos)
    Q_PROPERTY(double MinimumRate READ slowest)
    Q_PROPERTY(double MaximumRate READ fastest)
    Q_PROPERTY(bool CanGoNext READ hasFollowing)
    Q_PROPERTY(bool CanGoPrevious READ hasPrevious)
    Q_PROPERTY(bool CanPlay READ playable)
    Q_PROPERTY(bool CanPause READ playable)
    Q_PROPERTY(bool CanSeek READ playable)
    Q_PROPERTY(bool CanControl READ yes)
public:
    MprisPlayer(QObject *goal, Player *p) : QDBusAbstractAdaptor(goal), m_p(p) {}
    QString status() const;
    QString recurrence() const;
    void setRecurrence(const QString &how);
    double speed() const { return m_p->speed(); }
    void setSpeed(double r);
    bool random() const { return m_p->random(); }
    void setRandom(bool a) { m_p->setRandom(a); }
    QVariantMap details() const;
    double loudness() const { return m_p->isMuted() ? 0 : m_p->loudness() / 100.0; }
    void setLoudness(double h) { m_p->setLoudness(qRound(qBound(0.0, h, 1.0) * 100)); }
    qlonglong pos() const { return m_p->pos() * 1000; }
    double slowest() const { return 0.5; }
    double fastest() const { return 2; }
    bool hasFollowing() const { return m_p->hasFollowing(); }
    bool hasPrevious() const { return m_p->hasFile(); }
    bool playable() const { return m_p->hasFile() && m_p->error().isEmpty(); }
    bool yes() const { return true; }
public Q_SLOTS:
    void Next() { m_p->following(); }
    void Previous() { m_p->previous(); }
    void Pause() { m_p->setPlaying(false); }
    void PlayPause() { m_p->playPause(); }
    void Stop() { m_p->stopPlayback(); }
    void Play() { m_p->setPlaying(true); }
    void Seek(qlonglong Offset);
    void SetPosition(const QDBusObjectPath &TrackId, qlonglong Position);
    void OpenUri(const QString &Uri) { m_p->open_up({QUrl(Uri)}); }
Q_SIGNALS:
    void Seeked(qlonglong Position);
private:
    QDBusObjectPath track() const;
    Player *m_p;
};

class Mpris : public QObject
{
    Q_OBJECT
public:
    explicit Mpris(Player *p);
private:
    void report(QDBusAbstractAdaptor *iface, const QList<const char *> &properties);
};
