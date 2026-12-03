#include "Audio.h"
#include "Log.h"
#include <QFileInfo>
#include <QUrl>
#ifdef QME_HAS_AUDIO
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QSoundEffect>
#endif

AudioSystem::AudioSystem(QObject* parent) : QObject(parent) {}
AudioSystem::~AudioSystem() { stopAll(); }

bool AudioSystem::available()
{
#ifdef QME_HAS_AUDIO
    return true;
#else
    return false;
#endif
}

int AudioSystem::play(const QString& absPath, double volume, bool loop)
{
#ifdef QME_HAS_AUDIO
    if (!QFileInfo::exists(absPath)) {
        Log::warn("找不到音效檔：" + absPath);
        return -1;
    }
    int id = m_next++;
    if (absPath.endsWith(".wav", Qt::CaseInsensitive)) {
        auto* fx = new QSoundEffect(this);
        fx->setSource(QUrl::fromLocalFile(absPath));
        fx->setVolume(float(volume));
        fx->setLoopCount(loop ? QSoundEffect::Infinite : 1);
        connect(fx, &QSoundEffect::playingChanged, fx, [fx] {
            if (!fx->isPlaying() && fx->property("qme_started").toBool())
                fx->deleteLater();
        });
        connect(fx, &QSoundEffect::statusChanged, fx, [fx] {
            if (fx->status() == QSoundEffect::Ready && !fx->property("qme_started").toBool()) {
                fx->setProperty("qme_started", true);
                fx->play();
            } else if (fx->status() == QSoundEffect::Error) {
                fx->deleteLater();
            }
        });
        if (fx->status() == QSoundEffect::Ready) {
            fx->setProperty("qme_started", true);
            fx->play();
        }
        m_sounds.insert(id, fx);
    } else {
        auto* player = new QMediaPlayer(this);
        auto* out = new QAudioOutput(player);
        out->setVolume(float(volume));
        player->setAudioOutput(out);
        player->setSource(QUrl::fromLocalFile(absPath));
        player->setLoops(loop ? QMediaPlayer::Infinite : 1);
        connect(player, &QMediaPlayer::mediaStatusChanged, player, [player](QMediaPlayer::MediaStatus st) {
            if (st == QMediaPlayer::EndOfMedia || st == QMediaPlayer::InvalidMedia)
                player->deleteLater();
        });
        player->play();
        m_sounds.insert(id, player);
    }
    return id;
#else
    static bool warned = false;
    if (!warned) {
        warned = true;
        Log::warn("這個版本沒有編入 Qt Multimedia，音效已停用（安裝 Qt Multimedia 後重新建置即可）");
    }
    Q_UNUSED(absPath);
    Q_UNUSED(volume);
    Q_UNUSED(loop);
    return -1;
#endif
}

void AudioSystem::stop(int handle)
{
    QPointer<QObject> o = m_sounds.take(handle);
    if (!o)
        return;
#ifdef QME_HAS_AUDIO
    if (auto* fx = qobject_cast<QSoundEffect*>(o))
        fx->stop();
    if (auto* mp = qobject_cast<QMediaPlayer*>(o))
        mp->stop();
#endif
    o->deleteLater();
}

void AudioSystem::stopAll()
{
    for (int h : m_sounds.keys())
        stop(h);
}

void AudioSystem::setVolume(int handle, double volume)
{
#ifdef QME_HAS_AUDIO
    QObject* o = m_sounds.value(handle);
    if (auto* fx = qobject_cast<QSoundEffect*>(o))
        fx->setVolume(float(volume));
    if (auto* mp = qobject_cast<QMediaPlayer*>(o))
        if (mp->audioOutput())
            mp->audioOutput()->setVolume(float(volume));
#else
    Q_UNUSED(handle);
    Q_UNUSED(volume);
#endif
}

bool AudioSystem::isPlaying(int handle) const
{
    return !m_sounds.value(handle).isNull();
}
