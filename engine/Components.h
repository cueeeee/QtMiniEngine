#pragma once
// 內建元件：Transform / SpriteRenderer / SpriteAnimator / TextRenderer / UIButton / Rigidbody2D /
//           BoxCollider2D / CircleCollider2D / Camera / ParticleSystem / AudioSource / Script
#include "Component.h"
#include <algorithm>
#include <QPair>
#include <QHash>
#include <QJsonObject>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QVariantMap>
#include <vector>

class Transform : public Component {
public:
    QString typeName() const override { return "Transform"; }
    QList<Property> properties() override;
    bool removable() const override { return false; }

    QPointF position{0, 0};   // 世界單位 = 像素，Y 軸向上（跟 Unity 一樣）
    double rotation = 0;      // 角度，逆時針為正
    QPointF scale{1, 1};
};

class SpriteRenderer : public Component {
public:
    enum Shape { Rectangle, Ellipse, Triangle };
    QString typeName() const override { return "SpriteRenderer"; }
    QList<Property> properties() override;

    int shape = Rectangle;
    QString image;            // 相對於 assets/ 的路徑，有圖片時優先畫圖片
    QColor color{255, 255, 255};
    QPointF size{100, 100};
    bool flipX = false;
    bool flipY = false;
    int sortingOrder = 0;
    int columns = 1;          // Sprite Sheet：圖片切成 columns × rows 格
    int rows = 1;
    int frame = 0;            // 目前顯示第幾格（由左到右、由上到下）
    bool screenSpace = false; // true = UI 圖片：位置是螢幕像素（左上角）

    int frameCount() const { return std::max(1, columns) * std::max(1, rows); }
    QRect sourceRect(const QPixmap& pm) const;
};

// 播放 Sprite Sheet 動畫。clips 格式："idle:0, run:1-4, jump:5"
class SpriteAnimator : public Component {
public:
    QString typeName() const override { return "SpriteAnimator"; }
    QList<Property> properties() override;

    QString clips;
    QString clip;             // 目前播放的 clip（空白 = 整張 sheet）
    double fps = 10;
    bool loop = true;
    bool playing = true;

    void advance(double dt);  // 執行期每幀呼叫
    double time = 0;
    QString activeClip;

private:
    QPair<int, int> range(const QString& name, int total) const;
};

class TextRenderer : public Component {
public:
    enum Align { Left, Center, Right };
    QString typeName() const override { return "TextRenderer"; }
    QList<Property> properties() override;

    QString text = "Text";
    double fontSize = 32;
    QColor color{255, 255, 255};
    int alignment = Center;
    bool bold = false;
    bool screenSpace = false; // true = UI：位置是螢幕像素（左上角為原點，Y 向下）
    int sortingOrder = 100;
};

// UI 按鈕（螢幕座標，位置 = 左上角）。點擊時呼叫 target 物件腳本上的 method；
// target 空白 = 自己身上的腳本。method 也可以寫 "load:場景名" 或 "quit"。
class UIButton : public Component {
public:
    QString typeName() const override { return "UIButton"; }
    QList<Property> properties() override;

    QString text = "Button";
    QPointF size{220, 60};
    double fontSize = 24;
    QColor textColor{255, 255, 255};
    QColor normalColor{52, 120, 210};
    QColor hoverColor{80, 150, 240};
    QColor pressedColor{35, 85, 160};
    double cornerRadius = 10;
    QString target;
    QString method = "onClick";
    bool interactable = true;
    int sortingOrder = 200;

    bool hovered = false;     // 執行期狀態
    bool pressed = false;
};

class Rigidbody2D : public Component {
public:
    enum BodyType { Dynamic, Kinematic };
    QString typeName() const override { return "Rigidbody2D"; }
    QList<Property> properties() override;

    int bodyType = Dynamic;
    double mass = 1;
    double gravityScale = 1;
    double drag = 0;
    double bounciness = 0;
    QPointF velocity{0, 0};

    bool grounded = false;    // 執行期：是否站在地上
};

class BoxCollider2D : public Component {
public:
    QString typeName() const override { return "BoxCollider2D"; }
    QList<Property> properties() override;
    void onAddedInEditor() override;

    QPointF size{100, 100};
    QPointF offset{0, 0};
    bool isTrigger = false;
};

class CircleCollider2D : public Component {
public:
    QString typeName() const override { return "CircleCollider2D"; }
    QList<Property> properties() override;
    void onAddedInEditor() override;

    double radius = 50;
    QPointF offset{0, 0};
    bool isTrigger = false;
};

class Camera : public Component {
public:
    QString typeName() const override { return "Camera"; }
    QList<Property> properties() override;

    QColor background{49, 77, 121};
    double zoom = 1.0;
    bool lighting = false;            // 開啟 2D 光照：畫面先被環境光壓暗，再由 Light2D 照亮
    QColor ambient{28, 28, 44};
};

// 2D 點光源（需要主攝影機開啟 lighting）
class Light2D : public Component {
public:
    QString typeName() const override { return "Light2D"; }
    QList<Property> properties() override;

    QColor color{255, 220, 170};
    double radius = 200;
    double intensity = 1.0;
    double flicker = 0;               // 0~1，火把閃爍
};

// 格子地圖：用 tileset 圖片畫出大量方塊，可以自動產生合併後的碰撞盒
class Tilemap : public Component {
public:
    QString typeName() const override { return "Tilemap"; }
    QList<Property> properties() override;
    QJsonObject toJson() override;
    void fromJson(const QJsonObject& o) override;

    QString tileset;                  // 圖片資源
    int tileWidth = 32;               // tileset 中每格的像素大小
    int tileHeight = 32;
    QPointF cellSize{32, 32};         // 世界中每格的大小
    bool collision = false;
    QString solidTiles;               // 空白 = 全部都是實心；或寫 "0-3, 8"
    int sortingOrder = -5;

    int tileAt(const QPoint& cell) const { return cells.value(cell, -1); }
    void setTile(const QPoint& cell, int tile);   // tile < 0 = 清除
    bool isSolid(int tile) const;
    int columns(const QPixmap& sheet) const { return std::max(1, tileWidth > 0 ? sheet.width() / tileWidth : 1); }
    QRect sourceRect(const QPixmap& sheet, int tile) const;
    QRectF cellRect(const QPoint& cell) const;    // 本地座標（Y 向上）
    QPoint cellAt(const QPointF& local) const;
    const QList<QRectF>& solidRects();            // 合併後的實心區域（本地座標）
    QRect bounds() const;                         // 有內容的格子範圍

    QHash<QPoint, int> cells;

private:
    QList<QRectF> m_solidCache;
    bool m_dirty = true;
    QString m_cachedSolidSpec;
    QPointF m_cachedCellSize;
};

class ParticleSystem : public Component {
public:
    enum Shape { Circle, Square };
    QString typeName() const override { return "ParticleSystem"; }
    QList<Property> properties() override;

    bool emitting = true;
    double rate = 30;          // 每秒產生幾顆
    int burst = 0;             // 開始時一次噴出幾顆
    double duration = 0;       // 持續秒數（0 = 一直噴）
    int maxParticles = 500;
    double lifetime = 1.0;
    double speed = 150;
    double speedRandom = 0.3;  // 0~1
    double direction = 90;     // 角度（90 = 往上）
    double spread = 60;        // 散布角度
    double gravityScale = 0;
    double startSize = 14;
    double endSize = 2;
    QColor startColor{255, 210, 80};
    QColor endColor{255, 80, 40, 0};
    int shape = Circle;
    double emitRadius = 0;     // 從半徑內隨機位置噴出
    int sortingOrder = 10;

    struct Particle {
        QPointF pos, vel;
        double age = 0, life = 1;
    };
    std::vector<Particle> particles;   // 世界座標
    double emitAccum = 0;
    double elapsed = 0;
    bool burstDone = false;
    int pendingEmit = 0;

    void emitParticles(int count, const QPointF& origin);
    void simulate(double dt, const QPointF& origin, const QPointF& gravity);
    void reset();
};

class AudioSource : public Component {
public:
    QString typeName() const override { return "AudioSource"; }
    QList<Property> properties() override;

    QString clip;
    double volume = 1.0;
    bool loop = false;
    bool playOnStart = false;

    bool requestPlay = false;   // 腳本：this.getComponent("AudioSource").play = true
    bool requestStop = false;
    int handle = -1;            // 執行期
    bool started = false;
};

class ScriptComponent : public Component {
public:
    QString typeName() const override { return "Script"; }
    QList<Property> properties() override;
    bool allowMultiple() const override { return true; }
    QJsonObject toJson() override;
    void fromJson(const QJsonObject& o) override;

    QString script;           // 例如 "scripts/Player.js"
    QVariantMap fields;       // Inspector 上覆寫的公開欄位

    // 讀取腳本檔，找出頂層的 number / bool / string 欄位（= Unity 的 public 欄位）
    static QList<QPair<QString, QVariant>> discoverFields(const QString& relPath);
    // 把腳本檔（一個物件字面值 { ... }）包成可求值的運算式
    static QString wrapSource(const QString& code);
};
