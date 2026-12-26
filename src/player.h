// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "leven-player-core/src/lib.rs.h"
#include <QElapsedTimer>
#include <QObject>
#include <QSettings>
#include <QThreadPool>
#include <QUrl>
#include <QVariantList>
#include <atomic>
#include <memory>
#include <mpv/client.h>

// Bridge between libmpv, the core (queue, positions) and QML; times in milliseconds
class Player : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasFile READ hasFile NOTIFY fileChanged)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY fileChanged)
    Q_PROPERTY(QString label READ label NOTIFY fileChanged)
    Q_PROPERTY(QString artistName READ artistName NOTIFY fileChanged)
    Q_PROPERTY(QString album READ album NOTIFY fileChanged)
    Q_PROPERTY(QUrl wrapper READ wrapper NOTIFY fileChanged)
    Q_PROPERTY(QString error READ error NOTIFY fileChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY playingChanged)
    Q_PROPERTY(qint64 pos READ pos NOTIFY positionChanged)
    Q_PROPERTY(qint64 len READ len NOTIFY lengthChanged)
    Q_PROPERTY(int loudness READ loudness WRITE setLoudness NOTIFY loudnessChanged)
    Q_PROPERTY(bool isMuted READ isMuted WRITE setMuted NOTIFY loudnessChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QVariantList subtitles READ subtitles NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList sounds READ sounds NOTIFY tracksChanged)
    Q_PROPERTY(QStringList queue READ queue NOTIFY queueChanged)
    Q_PROPERTY(int current READ current NOTIFY orderChanged)
    Q_PROPERTY(bool hasFollowing READ hasFollowing NOTIFY orderChanged)
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY orderChanged)
    Q_PROPERTY(bool random READ random WRITE setRandom NOTIFY orderChanged)
    Q_PROPERTY(int recurrence READ recurrence WRITE setRecurrence NOTIFY orderChanged)
    Q_PROPERTY(bool wholeScreen MEMBER m_wholeScreen NOTIFY fullscreenChanged)
    Q_PROPERTY(double coveredBelow READ coveredBelow WRITE setCoveredBelow NOTIFY coveredBelowChanged)
public:
    explicit Player(QObject *parent);
    ~Player() override;

    mpv_handle *mpv() const { return m_mpv; }
    bool hasFile() const { return m_queue->current() >= 0; }
    bool isVideo() const { return m_isVideo; }
    QString label() const { return m_label; }
    QString artistName() const { return m_artistName; }
    QString album() const { return m_album; }
    QUrl wrapper() const { return m_wrapper; }
    QString error() const { return m_error; }
    bool loading() const { return m_loading || m_waitingForData; }
    bool isPlaying() const { return hasFile() && !m_paused && !m_end && m_error.isEmpty(); }
    qint64 pos() const { return m_pos; }
    qint64 len() const { return m_len; }
    int loudness() const { return m_loudness; }
    void setLoudness(int h);
    bool isMuted() const { return m_isMuted; }
    void setMuted(bool yes);
    double speed() const { return m_speed; }
    void setSpeed(double r);
    QVariantList subtitles() const { return m_subtitles; }
    QVariantList sounds() const { return m_sounds; }
    QStringList queue() const { return m_queueTitles; }
    int current() const { return m_queue->current(); }
    bool hasFollowing() const { return m_queue->has_following(); }
    bool hasPrevious() const { return m_queue->has_previous(); }
    bool random() const { return m_queue->random(); }
    void setRandom(bool yes);
    int recurrence() const { return m_queue->recurrence(); }
    void setRecurrence(int how);
    // Bottom share of the picture (0 to 1) covered by controls, subtitles move up by it
    double coveredBelow() const { return m_coveredBelow; }
    void setCoveredBelow(double ratio);
    QString address() const { return m_file.startsWith(u'/') ? QUrl::fromLocalFile(m_file).toString(QUrl::FullyEncoded) : m_file; }

    void openArguments(const QStringList &arguments);
    Q_INVOKABLE QVariant option(const QString &key, const QVariant &defaults) const { return m_options.value(key, defaults); }
    Q_INVOKABLE void saveOption(const QString &key, const QVariant &value) { m_options.setValue(key, value); }
    Q_INVOKABLE static QString time(qint64 ms, qint64 len);
    Q_INVOKABLE static QString suffixes(int kind);

public Q_SLOTS:
    void open_up(const QList<QUrl> &addresses);
    void playPause();
    void setPlaying(bool yes);
    void stopPlayback();
    void following();
    void previous();
    void go_over(int index);
    void jump(qint64 ms);
    void offset(qint64 ms) { jump(m_pos + ms); }
    void pickSubtitles(int id) { setMpv("sid", id > 0 ? QByteArray::number(id) : QByteArrayLiteral("no")); }
    void pickSound(int id) { setMpv("aid", QByteArray::number(id)); }
    void imageReady();

Q_SIGNALS:
    void fileChanged();
    void loadingChanged();
    void playingChanged();
    void positionChanged();
    void lengthChanged();
    void loudnessChanged();
    void speedChanged();
    void tracksChanged();
    void queueChanged();
    void orderChanged();
    void fullscreenChanged();
    void coveredBelowChanged();
    // Time jump outside normal playback (for MPRIS)
    void jumped(qint64 ms);
    void resumed(qint64 ms);
    // New video frame, emitted from the mpv thread
    void shot();
    void windowWanted();

private:
    void events();
    void propertyValue(const mpv_event_property &v);
    void loaded();
    void failed(int error);
    void playbackFinished();
    void load();
    void loadTracks();
    void loadTags();
    void searchCoverArt();
    void discardCoverArt();
    void savePosition();
    void alignSuspend();
    void setPosition(qint64 ms);
    void setLength(qint64 ms);
    void setLoading(bool loading, bool waiting);
    void setMpv(const char *name, const QByteArray &value);
    void command(const QByteArrayList &parts, quint64 marker = 0);
    QString trackName(const QVariantMap &track, int order) const;

    mpv_handle *m_mpv = nullptr;
    std::atomic_bool m_waking = false;
    rust::Box<core::Queue> m_queue;
    QSettings m_options;
    const QString m_memory;
    QThreadPool m_write;
    QThreadPool m_reading;
    quint64 m_opening = 0;

    QString m_file, m_label, m_artistName, m_album, m_error;
    QUrl m_wrapper;
    QStringList m_queueTitles;
    QVariantList m_subtitles, m_sounds;
    bool m_hasImage = false, m_waitingForFile = false;
    bool m_isVideo = false, m_loading = false, m_waitingForData = false, m_loaded = false;
    bool m_paused = false, m_end = false, m_isMuted = false, m_wholeScreen = false;
    int m_loudness = 100;
    double m_speed = 1, m_coveredBelow = 0;
    qint64 m_pos = 0, m_len = 0, m_saved = 0;
    // Seek target until mpv gets there
    qint64 m_goal = -1;
    QElapsedTimer m_sinceJump;
    quint64 m_loadingResult = 0;
    qint64 m_input = -1;
    bool m_stayingAwake = false;
    quint64 m_awakeRequest = 0;
    uint m_awakeCookie = 0;
};
