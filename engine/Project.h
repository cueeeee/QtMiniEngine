#pragma once
// Project —— 專案資料夾：project.json + scenes/*.scene + assets/
//   MyGame/
//     project.json
//     scenes/Main.scene
//     assets/scripts/*.js, assets/sprites/*.png
#include <QString>
#include <QStringList>

class Project {
public:
    QString root;
    QString name = "My Game";
    QString startScene = "Main";
    int width = 960;
    int height = 540;
    QString description;           // 範本說明（Project Hub 顯示用）
    double gravityX = 0;           // 重力（像素/秒²）
    double gravityY = -980;
    bool pixelArt = false;         // true：圖片放大時不模糊（像素風）
    static constexpr int kLayers = 8;
    QStringList layerNames{"Default", "Player", "Enemy", "Ground", "Projectile", "Pickup", "Layer 6", "Layer 7"};
    quint8 collisionMatrix[kLayers] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // bit j = 與圖層 j 碰撞
    bool layersCollide(int a, int b) const;
    void setLayersCollide(int a, int b, bool on);
    int layerIndex(const QString& name) const;

    bool load(const QString& dir);
    bool save() const;
    static bool create(const QString& dir, const QString& name);

    QString projectFile() const { return root + "/project.json"; }
    QString assetsDir() const { return root + "/assets"; }
    QString scenesDir() const { return root + "/scenes"; }
    QString scenePath(const QString& sceneName) const { return scenesDir() + "/" + sceneName + ".scene"; }
    QString assetAbs(const QString& rel) const { return assetsDir() + "/" + rel; }
    QString assetRel(const QString& abs) const;    // 絕對路徑 → assets 相對路徑（不在 assets 內回傳空字串）
    QStringList scenes() const;
    QStringList assets(const QString& kind) const; // "image" / "script" / "audio" / "prefab"
    static bool isImageFile(const QString& path);
    static bool isAudioFile(const QString& path);
    static QString kindOf(const QString& path);    // 依副檔名判斷資源類型

    static Project* current();
    static void setCurrent(Project* p);
};
