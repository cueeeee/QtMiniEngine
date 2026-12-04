#pragma once
// ProfilerPanel —— Play 模式下每一幀花多少時間（Update / Physics / LateUpdate / 其他 / Render）
#include <QTimer>
#include <QWidget>

class GameRuntime;

class ProfilerPanel : public QWidget {
    Q_OBJECT
public:
    explicit ProfilerPanel(QWidget* parent = nullptr);
    void setRuntime(GameRuntime* rt);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    GameRuntime* m_rt = nullptr;
    QTimer m_timer;
};
