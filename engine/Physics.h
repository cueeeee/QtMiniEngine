#pragma once
// Physics —— 簡易 2D 物理
//   重力、速度、阻力、彈性；BoxCollider2D（軸對齊方塊）與 CircleCollider2D（圓形）
//   Trigger、碰撞事件、Raycast、OverlapPoint / OverlapCircle
// 限制：方塊碰撞盒不隨旋轉；動態物體之間互相視為牆壁（不做動量交換）。
#include <QList>
#include <QPointF>
#include <QSet>

class Scene;
class GameObject;
class Component;
class BoxCollider2D;

struct AABB {
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
    bool overlaps(const AABB& o, double eps = 0.001) const
    {
        return maxX > o.minX + eps && minX < o.maxX - eps && maxY > o.minY + eps && minY < o.maxY - eps;
    }
};

// 世界座標中的碰撞形狀
struct ColliderShape {
    GameObject* go = nullptr;
    Component* comp = nullptr;
    bool trigger = false;
    bool circle = false;
    QPointF center;
    double radius = 0;
    AABB box;
};

struct ContactEvent {
    enum Kind { CollisionEnter, CollisionExit, TriggerEnter, TriggerExit };
    Kind kind;
    quint64 a;
    quint64 b;
};

struct RaycastHit {
    GameObject* go = nullptr;
    QPointF point;
    QPointF normal;
    double distance = 0;
};

class Physics {
public:
    QPointF gravity{0, -980};
    void step(Scene* scene, double dt, QList<ContactEvent>& events);
    void reset() { m_prev.clear(); }

    static AABB worldBox(GameObject* go, BoxCollider2D* col);
    static bool shapeOf(GameObject* go, Component* c, ColliderShape& out);   // c 不是碰撞元件時回傳 false
    static QList<ColliderShape> collectShapes(Scene* scene);
    // 回傳 a 要移動多少才能離開 b（沒有重疊回傳 false）
    static bool penetration(const ColliderShape& a, const ColliderShape& b, QPointF& mtv);

    static bool raycast(Scene* scene, QPointF origin, QPointF dir, double maxDist, RaycastHit& hit,
                        GameObject* ignore = nullptr, bool includeTriggers = false, int layerMask = -1);
    static QList<GameObject*> overlapPoint(Scene* scene, QPointF p, int layerMask = -1);
    static QList<GameObject*> overlapCircle(Scene* scene, QPointF c, double r, int layerMask = -1);
    static bool layersCollide(const GameObject* a, const GameObject* b);

private:
    struct Key {
        quint64 a, b;
        bool trigger;
        bool operator==(const Key& o) const { return a == o.a && b == o.b && trigger == o.trigger; }
    };
    friend size_t qHash(const Key& k, size_t seed) { return qHashMulti(seed, k.a, k.b, k.trigger); }
    QSet<Key> m_prev;
};
