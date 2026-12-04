#pragma once
// GameView —— 顯示執行中的遊戲（編輯器的 Game 分頁 / Player 視窗）
#include <QElapsedTimer>
#include <QList>
#include <QPointer>
#include <QWidget>

class GameRuntime;

class GameView : public QWidget {
    Q_OBJECT
public:
    explicit GameView(QWidget* parent = nullptr);
    void setRuntime(GameRuntime* rt);
    GameRuntime* runtime() const { return m_rt; }
    QString placeholderText = "按 ▶ Play 開始遊戲";
    bool showStats = false;
    bool showColliders = false;   // 除錯：顯示碰撞形狀

protected:
    bool event(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent* e) override;
    void keyReleaseEvent(QKeyEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    double uiScale() const;
    void updateMouse(const QPointF& pos);
    QPointer<GameRuntime> m_rt;
    QElapsedTimer m_fpsClock;
    QList<qint64> m_frames;
};
