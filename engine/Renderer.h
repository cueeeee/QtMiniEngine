#pragma once
// Renderer —— 用 QPainter 畫出場景（編輯器 Scene 視窗與遊戲共用）
#include <QColor>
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
};

struct RenderOptions {
    bool drawBackground = true;
    bool editorMode = false;      // 編輯器：UI 文字畫在遊戲攝影機框內、畫出非啟用物件的淡影
    QSize gameSize{960, 540};     // 專案解析度（編輯器顯示攝影機框用）
    CameraView gameCamera;        // 編輯器模式下 UI 文字對齊用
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
};
