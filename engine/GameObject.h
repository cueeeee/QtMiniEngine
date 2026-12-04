#pragma once
// GameObject —— 場景中的物件，一定有 Transform，其餘功能都由元件提供
#include "Components.h"
#include <QJsonObject>
#include <QList>
#include <QTransform>
#include <memory>
#include <vector>

class Scene;

class GameObject {
public:
    GameObject(quint64 id, const QString& name);
    ~GameObject();

    quint64 id = 0;
    QString name;
    QString tag;
    bool active = true;
    int layer = 0;            // 碰撞圖層 0~7（名稱與碰撞矩陣在 Project Settings）
    QString prefab;           // 來自哪個 prefab（assets 相對路徑），空白 = 一般物件

    Scene* scene = nullptr;
    GameObject* parent = nullptr;
    QList<GameObject*> children;
    std::vector<std::unique_ptr<Component>> components;

    Transform* transform() const;
    Component* addComponent(std::unique_ptr<Component> c);
    Component* addComponent(const QString& type);
    Component* getComponent(const QString& type) const;
    bool removeComponent(Component* c);
    int componentIndex(const Component* c) const;

    template <class T>
    T* get() const
    {
        for (const auto& c : components)
            if (auto* p = dynamic_cast<T*>(c.get()))
                return p;
        return nullptr;
    }

    QTransform localMatrix() const;
    QTransform worldMatrix() const;
    QPointF worldPosition() const;
    void setWorldPosition(const QPointF& p);
    double worldRotation() const;
    QPointF worldScale() const;
    bool activeInHierarchy() const;

    QJsonObject toJson() const;   // 含子物件
};
