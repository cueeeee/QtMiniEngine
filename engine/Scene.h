#pragma once
// Scene —— 擁有所有 GameObject，負責階層、複製、存讀檔
#include "GameObject.h"
#include <QJsonObject>
#include <QList>
#include <memory>
#include <vector>

class Scene {
public:
    Scene() = default;
    ~Scene();

    QString name = "Untitled";

    GameObject* createObject(const QString& name, GameObject* parent = nullptr, int index = -1, quint64 id = 0);
    void destroyObject(GameObject* go);   // 立即刪除（含子物件）
    void setParent(GameObject* go, GameObject* newParent, int index = -1, bool keepWorld = true);
    GameObject* duplicate(GameObject* go);
    GameObject* instantiateFromJson(const QJsonObject& o, GameObject* parent, bool keepIds, int index = -1);
    void clear();

    GameObject* findById(quint64 id) const;
    GameObject* find(const QString& name) const;
    QList<GameObject*> findAllWithTag(const QString& tag) const;
    QList<GameObject*> allInOrder() const;    // 深度優先（= Hierarchy 由上到下）
    const QList<GameObject*>& roots() const { return m_roots; }
    QList<GameObject*>& siblingsOf(GameObject* go);
    static bool isAncestor(const GameObject* ancestor, const GameObject* node);

    QJsonObject toJson() const;
    bool fromJson(const QJsonObject& o);
    bool save(const QString& path) const;
    bool load(const QString& path);

private:
    void attach(GameObject* go, GameObject* parent, int index);
    void detach(GameObject* go);

    std::vector<std::unique_ptr<GameObject>> m_objects;
    QList<GameObject*> m_roots;
    quint64 m_nextId = 1;
};
