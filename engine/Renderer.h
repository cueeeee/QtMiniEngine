#pragma once
// Renderer —— 用 QPainter 畫出場景（編輯器 Scene 視窗與遊戲共用）
#include <QColor>
#include <QList>
#include <QString>
#include <QPainter>
#include <QPointF>
#include <QSize>
#include <QTransform>

class Scene;
class GameObject;

struct CameraView {
    QPointF center{0, 0};
    double zoom = 1.0;
    QColor background{49, 77, 121};
    bool lighting = false;
    QColor ambient{28, 28, 44};
};

// 腳本 Draw API 的除錯圖形（世界座標，只顯示一幀）
struct DebugShape {
    enum Kind { Line, Rect, Circle, Text };
    Kind kind = Line;
    QPointF a, b;                 // Line：起點 / 終點；Rect：左下角 / 大小；Circle / Text：中心 / -
    double radius = 0;
    double width = 2;
    QColor color{255, 80, 80};
    QString text;
};

struct RenderOptions {
    bool drawBackground = true;
    bool editorMode = false;      // 編輯器：UI 文字畫在遊戲攝影機框內
    QSize gameSize{960, 540};     // 專案解析度（編輯器顯示攝影機框用）
    CameraView gameCamera;        // 編輯器模式下 UI 對齊、光照設定用
    bool lighting = true;         // 是否套用 2D 光照（仍需攝影機開啟 lighting）
    bool animateLights = true;    // 火把閃爍
    const QList<DebugShape>* debug = nullptr;
};

class Renderer {
public:
    static CameraView mainCamera(Scene* scene);
    static QTransform viewTransform(const CameraView& cam, const QSizeF& viewport);
    static void render(QPainter& p, Scene* scene, const CameraView& cam, const QSizeF& viewport,
                       const RenderOptions& opt = {});
    // 物件在自身座標中的可點選範圍（Sprite 大小 / 文字範圍 / 預設方塊）
    static QRectF localBounds(GameObject* go);
    // UI（Screen Space）元素：螢幕座標的範圍；不是 UI 回傳空矩形
    static QRectF uiBounds(GameObject* go);
    static bool isUI(GameObject* go);
    // 編輯器：UI 螢幕座標 → 編輯器畫面座標
    static QTransform editorUiTransform(const RenderOptions& opt, const QTransform& view);
    // 畫出所有碰撞形狀的外框（Scene 視窗 Gizmo、Game 視窗除錯）
    static void drawColliders(QPainter& p, Scene* scene, const QTransform& view);
};
