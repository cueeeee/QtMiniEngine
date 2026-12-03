#pragma once
// AudioSystem —— 播放音效 / 音樂（需要 Qt Multimedia；沒有的話會安靜地略過並提示一次）
//   .wav → QSoundEffect（低延遲，適合音效）
//   其他（mp3/ogg/m4a/flac）→ QMediaPlayer（適合背景音樂）
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>

class AudioSystem : public QObject {
    Q_OBJECT
public:
    explicit AudioSystem(QObject* parent = nullptr);
    ~AudioSystem() override;
    static bool available();

    int play(const QString& absPath, double volume = 1.0, bool loop = false);   // 回傳 handle（失敗 -1）
    void stop(int handle);
    void stopAll();
    void setVolume(int handle, double volume);
    bool isPlaying(int handle) const;

private:
    QHash<int, QPointer<QObject>> m_sounds;
    int m_next = 1;
};
