// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "player.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <cmath>

using namespace Qt::StringLiterals;

static rust::String rs(const QString &s)
{
    const QByteArray b = s.toUtf8();
    return rust::String::lossy(b.constData(), b.size());
}
static QString qs(const rust::String &s)
{
    return QString::fromUtf8(s.data(), qsizetype(s.size()));
}
static rust::Str cutout(const QByteArray &b)
{
    return rust::Str(b.constData(), b.size());
}
static QString statusFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::StateLocation);
}
static QString fileName(const QString &path)
{
    const QString name = QFileInfo(path).completeBaseName();
    return name.isEmpty() ? path : name;
}
static QVariant fromNode(const mpv_node &u)
{
    switch (u.format) {
    case MPV_FORMAT_STRING: return QString::fromUtf8(u.u.string);
    case MPV_FORMAT_FLAG: return bool(u.u.flag);
    case MPV_FORMAT_INT64: return qint64(u.u.int64);
    case MPV_FORMAT_DOUBLE: return u.u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList l;
        for (int i = 0; i < u.u.list->num; ++i)
            l << fromNode(u.u.list->values[i]);
        return l;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap m;
        for (int i = 0; i < u.u.list->num; ++i)
            m.insert(QString::fromUtf8(u.u.list->keys[i]), fromNode(u.u.list->values[i]));
        return m;
    }
    default: return {};
    }
}
static QVariant read(mpv_handle *mpv, const char *name)
{
    mpv_node node;
    if (mpv_get_property(mpv, name, MPV_FORMAT_NODE, &node) < 0)
        return {};
    const QVariant v = fromNode(node);
    mpv_free_node_contents(&node);
    return v;
}

Player::Player(QObject *parent)
    : QObject(parent), m_queue(core::new_queue()), m_options(statusFolder() + u"/options.ini"_s, QSettings::IniFormat), m_memory(statusFolder() + u"/pos.tsv"_s)
{
    m_write.setMaxThreadCount(1);
    m_reading.setMaxThreadCount(2);
    m_mpv = mpv_create();
    if (!m_mpv)
        qFatal("libmpv failed to start");
    // Playback only: no user config, scripts, keys or on-screen controls
    static constexpr const char *options[][2] = {{"config", "no"}, {"terminal", "no"}, {"load-scripts", "no"}, {"osc", "no"}, {"osd-level", "0"}, {"ytdl", "no"},
        {"input-default-bindings", "no"}, {"input-vo-keyboard", "no"}, {"vo", "libmpv"}, {"hwdec", "auto-safe"}, {"video-timing-offset", "0"}, {"idle", "yes"},
        {"keep-open", "yes"}, {"keep-open-pause", "no"}, {"audio-display", "no"}, {"sub-auto", "fuzzy"}, {"volume-max", "100"}, {"audio-client-name", PROJECT_ID ".player"},
        // Default filters use a weight texture, broken in some runs (libmpv 0.41, Mesa 26.2)
        {"scale", "bicubic_fast"}, {"cscale", "bilinear"}, {"dscale", "bilinear"}};
    for (const auto &[name, value] : options)
        if (mpv_set_option_string(m_mpv, name, value) < 0)
            qWarning("libmpv does not know option %s", name);
    if (const QByteArray record = qgetenv("PLAYER_LOG"); !record.isEmpty())
        mpv_set_option_string(m_mpv, "log-file", record);
    if (const int error = mpv_initialize(m_mpv); error < 0)
        qFatal("libmpv: %s", mpv_error_string(error));

    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "paused-for-cache", MPV_FORMAT_FLAG);
    for (const char *name : {"track-list", "sid", "aid", "metadata"})
        mpv_observe_property(m_mpv, 0, name, MPV_FORMAT_NONE);
    // Called from the mpv thread, handled in the main one; repeated wakeups coalesce
    mpv_set_wakeup_callback(m_mpv, [](void *p) {
        auto *self = static_cast<Player *>(p);
        if (!self->m_waking.exchange(true))
            QMetaObject::invokeMethod(self, &Player::events, Qt::QueuedConnection);
    }, this);

    setLoudness(m_options.value("loudness", 100).toInt());
    m_queue->set_random(m_options.value("random", false).toBool(), QRandomGenerator::global()->generate64());
    m_queue->set_recurrence(quint8(m_options.value("recurrence", 0).toInt()));
    connect(this, &Player::playingChanged, this, &Player::alignSuspend);
    connect(this, &Player::fileChanged, this, &Player::alignSuspend);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        savePosition();
        m_options.setValue("loudness", m_loudness);
        m_write.waitForDone();
        discardCoverArt();
    });
}

Player::~Player()
{
    m_reading.waitForDone();
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
    mpv_terminate_destroy(m_mpv);
}

QString Player::time(qint64 ms, qint64 len)
{
    return qs(core::time(ms, len));
}

QString Player::suffixes(int kind)
{
    QStringList l;
    for (const auto &p : core::suffixes(quint8(kind)))
        l << u"*."_s + qs(p);
    return l.join(u' ');
}

void Player::setMpv(const char *name, const QByteArray &value)
{
    const char *h = value.constData();
    mpv_set_property_async(m_mpv, 0, name, MPV_FORMAT_STRING, &h);
}

void Player::command(const QByteArrayList &parts, quint64 marker)
{
    QList<const char *> p;
    for (const auto &c : parts)
        p << c.constData();
    p << nullptr;
    mpv_command_async(m_mpv, marker, p.data());
}


void Player::openArguments(const QStringList &arguments)
{
    QList<QUrl> addresses;
    for (const auto &a : arguments)
        addresses << QUrl::fromUserInput(a, QDir::currentPath(), QUrl::AssumeLocalFile);
    open_up(addresses);
}

void Player::open_up(const QList<QUrl> &addresses)
{
    rust::Vec<rust::String> paths;
    for (const auto &a : addresses) {
        const QString path = a.isLocalFile() ? QFileInfo(a.toLocalFile()).absoluteFilePath() : a.toString(QUrl::FullyEncoded);
        if (core::kind(cutout(path.toUtf8())) == 3) {
            if (m_loaded)
                command({"sub-add", path.toUtf8(), "select"});
        } else if (a.isLocalFile() || a.scheme() == "http"_L1 || a.scheme() == "https"_L1) {
            paths.push_back(rs(path));
        }
    }
    if (paths.empty())
        return;
    m_reading.start([this, paths = std::move(paths), opening = ++m_opening]() mutable {
        auto found = std::make_shared<rust::Vec<rust::String>>(core::find(paths));
        QMetaObject::invokeMethod(this, [this, found, opening, first = paths[0]] {
            if (opening != m_opening)
                return;
            savePosition();
            QStringList titles;
            for (const auto &c : *found)
                titles << fileName(qs(c));
            m_queue->apply(std::move(*found), first);
            m_queueTitles = titles;
            Q_EMIT queueChanged();
            load();
        }, Qt::QueuedConnection);
    });
}

void Player::go_over(int index)
{
    savePosition();
    if (index >= 0 && m_queue->go_over(size_t(index)))
        load();
}

void Player::following()
{
    savePosition();
    if (m_queue->following(false) >= 0)
        load();
}

void Player::previous()
{
    // First rewind to start; go to previous only near the start
    if (m_pos > 3000 || !hasPrevious())
        return jump(0);
    savePosition();
    if (m_queue->previous() >= 0)
        load();
}

void Player::setRandom(bool yes)
{
    m_queue->set_random(yes, QRandomGenerator::global()->generate64());
    m_options.setValue("random", yes);
    Q_EMIT orderChanged();
}

void Player::setRecurrence(int how)
{
    m_queue->set_recurrence(quint8(qBound(0, how, 2)));
    m_options.setValue("recurrence", recurrence());
    Q_EMIT orderChanged();
}

void Player::load()
{
    const int index = m_queue->current();
    if (index < 0)
        return;
    // Without ready rendering mpv would discard the video
    m_waitingForFile = !m_hasImage;
    if (m_waitingForFile)
        return;
    m_file = qs(m_queue->file(size_t(index)));
    m_label = fileName(m_file);
    m_artistName.clear();
    m_album.clear();
    m_error.clear();
    m_subtitles.clear();
    m_sounds.clear();
    discardCoverArt();
    m_loaded = m_end = m_paused = false;
    m_goal = -1;
    m_input = -1;
    m_write.waitForDone();
    const qint64 od = core::memory_position(cutout(m_memory.toUtf8()), cutout(m_file.toUtf8()));
    m_saved = qMax(od, qint64(0));
    setLength(0);
    setPosition(m_saved);
    setLoading(true, false);
    setMpv("pause", "no");
    command({"loadfile", m_file.toUtf8(), "replace", "-1", "start=" + QByteArray::number(double(m_saved) / 1000, 'f', 3)}, ++m_loadingResult);
    Q_EMIT orderChanged();
    Q_EMIT fileChanged();
    Q_EMIT tracksChanged();
    Q_EMIT playingChanged();
    if (od > 0)
        Q_EMIT resumed(od);
}

void Player::imageReady()
{
    m_hasImage = true;
    if (m_waitingForFile)
        load();
}


void Player::setPlaying(bool yes)
{
    if (!m_loaded && !m_loading)
        return;
    if (yes && m_end)
        jump(0);
    m_paused = !yes;
    setMpv("pause", yes ? "no" : "yes");
    if (!yes)
        savePosition();
    Q_EMIT playingChanged();
}

void Player::playPause()
{
    setPlaying(!isPlaying());
}

void Player::stopPlayback()
{
    setPlaying(false);
    jump(0);
}

void Player::jump(qint64 ms)
{
    if (!m_loaded)
        return;
    m_goal = qBound(qint64(0), ms, qMax(m_len, qint64(0)));
    m_sinceJump.start();
    m_end = false;
    setPosition(m_goal);
    command({"seek", QByteArray::number(double(m_goal) / 1000, 'f', 3), "absolute+exact"});
    Q_EMIT playingChanged();
}

void Player::setLoudness(int h)
{
    m_loudness = qBound(0, h, 100);
    setMpv("volume", QByteArray::number(m_loudness));
    if (m_isMuted && m_loudness > 0)
        setMuted(false);
    Q_EMIT loudnessChanged();
}

void Player::setMuted(bool yes)
{
    m_isMuted = yes;
    setMpv("mute", yes ? "yes" : "no");
    Q_EMIT loudnessChanged();
}

void Player::setSpeed(double r)
{
    m_speed = std::isfinite(r) ? qBound(0.5, r, 2.0) : 1;
    setMpv("speed", QByteArray::number(m_speed, 'f', 2));
    Q_EMIT speedChanged();
}

void Player::setCoveredBelow(double ratio)
{
    ratio = qBound(0.0, ratio, 0.5);
    if (qFuzzyCompare(1 + ratio, 1 + m_coveredBelow))
        return;
    m_coveredBelow = ratio;
    setMpv("sub-pos", QByteArray::number(100 * (1 - ratio), 'f', 1));
    Q_EMIT coveredBelowChanged();
}


void Player::events()
{
    m_waking = false;
    while (true) {
        const mpv_event *u = mpv_wait_event(m_mpv, 0);
        switch (u->event_id) {
        case MPV_EVENT_NONE:
        case MPV_EVENT_SHUTDOWN:
            return;
        case MPV_EVENT_COMMAND_REPLY:
            if (u->reply_userdata && u->reply_userdata == m_loadingResult) {
                if (u->error < 0)
                    failed(u->error);
                else
                    m_input = fromNode(static_cast<mpv_event_command *>(u->data)->result).toMap().value(u"playlist_entry_id"_s, -1).toLongLong();
            }
            break;
        case MPV_EVENT_FILE_LOADED:
            // The previous file may still report when switching quickly
            if (read(m_mpv, "playlist/0/id").toLongLong() == m_input || m_input < 0)
                loaded();
            break;
        case MPV_EVENT_END_FILE: {
            const auto *end = static_cast<mpv_event_end_file *>(u->data);
            if (end->reason == MPV_END_FILE_REASON_ERROR && end->playlist_entry_id == m_input)
                failed(end->error);
            break;
        }
        case MPV_EVENT_PLAYBACK_RESTART:
            if (m_goal >= 0 && m_loaded) {
                // While dragging, an older seek finishes first; the handle must not jump back
                const qint64 ted = qRound64(read(m_mpv, "time-pos").toDouble() * 1000);
                if (qAbs(ted - m_goal) < 1000 || m_sinceJump.elapsed() > 1500) {
                    m_goal = -1;
                    setPosition(ted);
                    // No time updates while paused, save now
                    if (m_paused)
                        savePosition();
                    Q_EMIT jumped(ted);
                }
            }
            break;
        case MPV_EVENT_PROPERTY_CHANGE:
            if (m_loaded || !qstrcmp(static_cast<mpv_event_property *>(u->data)->name, "paused-for-cache"))
                propertyValue(*static_cast<mpv_event_property *>(u->data));
            break;
        default:
            break;
        }
    }
}

void Player::propertyValue(const mpv_event_property &v)
{
    const QLatin1StringView name(v.name);
    if (name == "track-list"_L1 || name == "sid"_L1 || name == "aid"_L1)
        return loadTracks();
    if (name == "metadata"_L1) {
        loadTags();
        Q_EMIT fileChanged();
        return;
    }
    if (v.format == MPV_FORMAT_DOUBLE) {
        const qint64 ms = qRound64(*static_cast<double *>(v.data) * 1000);
        if (name == "duration"_L1)
            return setLength(ms);
        if (m_goal >= 0 && m_sinceJump.elapsed() < 3000)
            return;
        m_goal = -1;
        // mpv reports every frame; redraw the timeline only when it moves at least a pixel
        if (qAbs(ms - m_pos) >= qBound(qint64(40), m_len / 1500, qint64(250)) || ms / 1000 != m_pos / 1000)
            setPosition(ms);
        if (qAbs(m_pos - m_saved) > 15000)
            savePosition();
    } else if (v.format == MPV_FORMAT_FLAG) {
        const bool yes = *static_cast<int *>(v.data);
        if (name == "paused-for-cache"_L1)
            setLoading(m_loading, yes);
        else if (yes && !m_end)
            playbackFinished();
    }
}

void Player::loaded()
{
    m_loaded = true;
    setLoading(false, m_waitingForData);
    setLength(qRound64(read(m_mpv, "duration").toDouble() * 1000));
    loadTracks();
    loadTags();
    if (!m_isVideo)
        searchCoverArt();
    Q_EMIT fileChanged();
    Q_EMIT playingChanged();
}

void Player::failed(int error)
{
    m_loaded = false;
    m_isVideo = false;
    setLoading(false, false);
    const QString name = QFileInfo(m_file).fileName();
    if (m_file.startsWith(u'/') && !QFileInfo::exists(m_file))
        m_error = tr("“%1” is no longer there. It may have been moved or deleted.").arg(name);
    else if (m_file.startsWith(u'/') && !QFileInfo(m_file).isReadable())
        m_error = tr("“%1” can't be opened. You don't have permission to read it.").arg(name);
    else if (!m_file.startsWith(u'/') && error == MPV_ERROR_LOADING_FAILED)
        m_error = tr("The address can't be opened. Check your internet connection.");
    else if (error == MPV_ERROR_AO_INIT_FAILED)
        m_error = tr("There is no sound output to play “%1” on. Check the sound settings.").arg(name);
    else
        m_error = tr("“%1” can't be played. The file is damaged or it isn't a video or music.").arg(name);
    setPosition(0);
    setLength(0);
    Q_EMIT fileChanged();
    Q_EMIT playingChanged();
}

void Player::playbackFinished()
{
    m_end = true;
    setPosition(m_len);
    savePosition();
    if (m_queue->following(true) >= 0)
        load();
    else
        Q_EMIT playingChanged();
}

void Player::loadTags()
{
    QVariantMap markers;
    for (const auto m = read(m_mpv, "metadata").toMap(); const auto &[key, value] : m.asKeyValueRange())
        markers.insert(key.toLower(), value);
    m_artistName = markers.value(u"artist"_s, markers.value(u"album_artist"_s)).toString();
    m_album = markers.value(u"album"_s).toString();
    // Video title tags often hold a program or website name, the file name is better
    const QString label = markers.value(u"title"_s).toString();
    m_label = m_isVideo || label.isEmpty() ? fileName(m_file) : label;
}

QString Player::trackName(const QVariantMap &track, int order) const
{
    QString language;
    if (const QString code = track.value(u"lang"_s).toString().section(u'-', 0, 0); !code.isEmpty() && code != "und"_L1) {
        switch (QLocale::codeToLanguage(code)) {
        case QLocale::AnyLanguage: language = code; break;
        case QLocale::Czech: language = tr("Czech"); break;
        case QLocale::Slovak: language = tr("Slovak"); break;
        case QLocale::English: language = tr("English"); break;
        case QLocale::German: language = tr("German"); break;
        case QLocale::French: language = tr("French"); break;
        case QLocale::Spanish: language = tr("Spanish"); break;
        case QLocale::Italian: language = tr("Italian"); break;
        case QLocale::Polish: language = tr("Polish"); break;
        case QLocale::Hungarian: language = tr("Hungarian"); break;
        case QLocale::Russian: language = tr("Russian"); break;
        case QLocale::Ukrainian: language = tr("Ukrainian"); break;
        case QLocale::Japanese: language = tr("Japanese"); break;
        default: language = QLocale(QLocale::codeToLanguage(code)).nativeLanguageName();
        }
    }
    QString label = track.value(u"title"_s).toString();
    // The menu is narrow and does not elide text
    if (label.size() > 22)
        label = label.left(21).trimmed() + u'…';
    if (language.isEmpty())
        return label.isEmpty() ? tr("track %1").arg(order) : label;
    return label.isEmpty() ? language : language + u", "_s + label;
}

void Player::loadTracks()
{
    QVariantList subtitles, sounds;
    bool video = false;
    for (const auto tracks = read(m_mpv, "track-list").toList(); const auto &entry : tracks) {
        const QVariantMap s = entry.toMap();
        const QString kind = s.value(u"type"_s).toString();
        if (kind == "video"_L1) {
            video |= !s.value(u"albumart"_s).toBool() && !s.value(u"image"_s).toBool();
            continue;
        }
        QVariantList &destination = kind == "sub"_L1 ? subtitles : sounds;
        destination << QVariantMap{{u"id"_s, s.value(u"id"_s)}, {u"text"_s, trackName(s, int(destination.size()) + 1)}, {u"chosenCount"_s, s.value(u"selected"_s).toBool()}};
    }
    if (video != m_isVideo) {
        m_isVideo = video;
        Q_EMIT fileChanged();
    }
    if (subtitles == m_subtitles && sounds == m_sounds)
        return;
    m_subtitles = subtitles;
    m_sounds = sounds;
    Q_EMIT tracksChanged();
}

void Player::searchCoverArt()
{
    m_reading.start([this, file = m_file, loadingResult = m_loadingResult] {
        const auto data = core::wrapper(cutout(file.toUtf8()));
        if (data.empty())
            return;
        // As a file so the panel can show the cover via MPRIS; deleted when the track ends
        const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/%1-wrapper-%2-%3"_s.arg(QCoreApplication::applicationName()).arg(QCoreApplication::applicationPid()).arg(loadingResult);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(reinterpret_cast<const char *>(data.data()), qint64(data.size())) != qint64(data.size())) {
            f.remove();
            return;
        }
        f.close();
        QMetaObject::invokeMethod(this, [this, path, loadingResult] {
            if (loadingResult != m_loadingResult || !m_loaded) {
                QFile::remove(path);
                return;
            }
            m_wrapper = QUrl::fromLocalFile(path);
            Q_EMIT fileChanged();
        }, Qt::QueuedConnection);
    });
}

void Player::discardCoverArt()
{
    if (!m_wrapper.isEmpty())
        QFile::remove(m_wrapper.toLocalFile());
    m_wrapper.clear();
}

void Player::savePosition()
{
    if (!m_loaded || !m_file.startsWith(u'/'))
        return;
    m_saved = m_pos;
    // Writing waits for disk, it would stutter video in the main thread
    m_write.start([memory = m_memory.toUtf8(), file = m_file.toUtf8(), pos = m_pos, len = m_len, video = m_isVideo] {
        if (!core::memory_write(cutout(memory), cutout(file), pos, len, video))
            qWarning("Could not save the position to %s", memory.constData());
    });
}

void Player::setPosition(qint64 ms)
{
    if (ms == m_pos)
        return;
    m_pos = ms;
    Q_EMIT positionChanged();
}

void Player::setLength(qint64 ms)
{
    if (ms == m_len)
        return;
    m_len = ms;
    Q_EMIT lengthChanged();
}

void Player::setLoading(bool loading, bool waiting)
{
    if (loading == m_loading && waiting == m_waitingForData)
        return;
    m_loading = loading;
    m_waitingForData = waiting;
    Q_EMIT loadingChanged();
}

// Keep the screen on during films; a missing service is ignored
void Player::alignSuspend()
{
    const bool wants = isPlaying() && m_isVideo;
    if (wants == m_stayingAwake)
        return;
    m_stayingAwake = wants;
    const auto calling = [](const QString &method_name, const QVariantList &params) {
        auto z = QDBusMessage::createMethodCall(u"org.freedesktop.ScreenSaver"_s, u"/org/freedesktop/ScreenSaver"_s, u"org.freedesktop.ScreenSaver"_s, method_name);
        z.setArguments(params);
        return QDBusConnection::sessionBus().asyncCall(z);
    };
    ++m_awakeRequest;
    if (!wants) {
        if (m_awakeCookie)
            calling(u"UnInhibit"_s, {m_awakeCookie});
        m_awakeCookie = 0;
        return;
    }
    auto *waiting = new QDBusPendingCallWatcher(calling(u"Inhibit"_s, {QCoreApplication::applicationName(), tr("Playing a video")}), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [this, waiting, calling, request = m_awakeRequest] {
        waiting->deleteLater();
        const QDBusPendingReply<uint> answer = *waiting;
        if (answer.isError())
            return;
        if (request == m_awakeRequest)
            m_awakeCookie = answer.value();
        else
            calling(u"UnInhibit"_s, {answer.value()});
    });
}
