#pragma once
// Prefab —— 把物件（含子物件、元件、腳本欄位）存成 assets/*.prefab，可以重複產生
#include <QJsonObject>
#include <QPointF>
#include <QString>

class Scene;
class GameObject;

namespace Prefab {
bool isPrefabPath(const QString& s);
QJsonObject load(const QString& relPath);                 // 有快取（檔案修改時自動重讀）
bool save(const QString& relPath, GameObject* go);          // 存檔並把 go 標記為這個 prefab 的實例
GameObject* instantiate(Scene* scene, const QString& relPath, GameObject* parent = nullptr,
                        int index = -1);
void clearCache();
}
