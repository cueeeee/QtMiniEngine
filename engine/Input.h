#pragma once
// Input —— 鍵盤 / 滑鼠狀態（Input.getKey / getKeyDown / getKeyUp）
#include <QPointF>
#include <QSet>
#include <QString>

class QKeyEvent;

class Input {
public:
    static void keyPressed(QKeyEvent* e);
    static void keyReleased(QKeyEvent* e);
    static void mousePressed(int button);
    static void mouseReleased(int button);
    static void endFrame();     // 每幀結束清掉「剛按下 / 剛放開」
    static void reset();

    static bool key(const QString& name);
    static bool keyDown(const QString& name);
    static bool keyUp(const QString& name);
    static bool mouse(int button);
    static bool mouseDown(int button);
    static bool mouseUp(int button);

    static QString keyName(int qtKey);
    static QString normalize(const QString& name);

    static QPointF mouseWorld;
    static QPointF mouseScreen;   // 遊戲畫面座標（以專案解析度為準，左上為原點）

private:
    static QSet<QString> s_held, s_down, s_up;
    static QSet<int> s_mouseHeld, s_mouseDown, s_mouseUp;
};
