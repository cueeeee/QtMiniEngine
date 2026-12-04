#include "Physics.h"
#include "Project.h"
#include "Scene.h"
#include <algorithm>
#include <cmath>
#include <limits>

static double len(QPointF p) { return std::hypot(p.x(), p.y()); }

AABB Physics::worldBox(GameObject* go, BoxCollider2D* col)
{
    QTransform m = go->worldMatrix();
    QPointF c = m.map(col->offset);
    double sx = std::hypot(m.m11(), m.m12());
    double sy = std::hypot(m.m21(), m.m22());
    double hw = std::abs(col->size.x() * sx) / 2;
    double hh = std::abs(col->size.y() * sy) / 2;
    return {c.x() - hw, c.y() - hh, c.x() + hw, c.y() + hh};
}

bool Physics::shapeOf(GameObject* go, Component* c, ColliderShape& s)
{
    if (!c->enabled)
        return false;
    s.go = go;
    s.comp = c;
    if (auto* b = dynamic_cast<BoxCollider2D*>(c)) {
        s.circle = false;
        s.trigger = b->isTrigger;
        s.box = worldBox(go, b);
        s.center = QPointF((s.box.minX + s.box.maxX) / 2, (s.box.minY + s.box.maxY) / 2);
        return true;
    }
    if (auto* cc = dynamic_cast<CircleCollider2D*>(c)) {
        QTransform m = go->worldMatrix();
        double scale = std::max(std::hypot(m.m11(), m.m12()), std::hypot(m.m21(), m.m22()));
        s.circle = true;
        s.trigger = cc->isTrigger;
        s.center = m.map(cc->offset);
        s.radius = std::abs(cc->radius * scale);
        s.box = {s.center.x() - s.radius, s.center.y() - s.radius, s.center.x() + s.radius, s.center.y() + s.radius};
        return true;
    }
    return false;
}

bool Physics::layersCollide(const GameObject* a, const GameObject* b)
{
    Project* p = Project::current();
    return !p || p->layersCollide(a->layer, b->layer);
}

QList<ColliderShape> Physics::collectShapes(Scene* scene)
{
    QList<ColliderShape> out;
    for (GameObject* go : scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        for (const auto& c : go->components) {
            if (auto* tm = dynamic_cast<Tilemap*>(c.get())) {   // Tilemap：每個合併後的矩形都是一個方塊碰撞盒
                if (!tm->enabled || !tm->collision)
                    continue;
                QTransform m = go->worldMatrix();
                for (const QRectF& r : tm->solidRects()) {
                    QRectF w = m.mapRect(r);
                    ColliderShape s;
                    s.go = go;
                    s.comp = tm;
                    s.box = {w.left(), w.top(), w.right(), w.bottom()};
                    s.center = w.center();
                    out.append(s);
                }
                continue;
            }
            ColliderShape s;
            if (shapeOf(go, c.get(), s))
                out.append(s);
        }
    }
    return out;
}

// 圓 vs 方塊：回傳把圓推出方塊的向量
static bool circleBox(QPointF c, double r, const AABB& b, QPointF& mtv)
{
    double qx = std::clamp(c.x(), b.minX, b.maxX);
    double qy = std::clamp(c.y(), b.minY, b.maxY);
    QPointF d = c - QPointF(qx, qy);
    double dist = len(d);
    if (dist > 1e-9) {
        if (dist >= r - 0.001)
            return false;
        mtv = d / dist * (r - dist);
        return true;
    }
    // 圓心在方塊內：往最近的邊推出去
    double left = c.x() - b.minX, right = b.maxX - c.x(), down = c.y() - b.minY, up = b.maxY - c.y();
    double m = std::min({left, right, down, up});
    if (m == left) mtv = QPointF(-(left + r), 0);
    else if (m == right) mtv = QPointF(right + r, 0);
    else if (m == down) mtv = QPointF(0, -(down + r));
    else mtv = QPointF(0, up + r);
    return true;
}

bool Physics::penetration(const ColliderShape& a, const ColliderShape& b, QPointF& mtv)
{
    if (!a.box.overlaps(b.box, 0.0))
        return false;
    if (!a.circle && !b.circle) {
        double ox = std::min(a.box.maxX - b.box.minX, b.box.maxX - a.box.minX);
        double oy = std::min(a.box.maxY - b.box.minY, b.box.maxY - a.box.minY);
        if (ox <= 0.001 || oy <= 0.001)
            return false;
        if (ox < oy)
            mtv = QPointF(a.center.x() < b.center.x() ? -ox : ox, 0);
        else
            mtv = QPointF(0, a.center.y() < b.center.y() ? -oy : oy);
        return true;
    }
    if (a.circle && b.circle) {
        QPointF d = a.center - b.center;
        double dist = len(d), sum = a.radius + b.radius;
        if (dist >= sum - 0.001)
            return false;
        mtv = dist > 1e-9 ? d / dist * (sum - dist) : QPointF(0, sum);
        return true;
    }
    if (a.circle)
        return circleBox(a.center, a.radius, b.box, mtv);
    QPointF m;
    if (!circleBox(b.center, b.radius, a.box, m))
        return false;
    mtv = -m;
    return true;
}

void Physics::step(Scene* scene, double dt, QList<ContactEvent>& events)
{
    QList<ColliderShape> shapes = collectShapes(scene);
    QSet<Key> current;
    auto addContact = [&](GameObject* a, GameObject* b, bool trigger) {
        current.insert(Key{std::min(a->id, b->id), std::max(a->id, b->id), trigger});
    };
    auto related = [](GameObject* a, GameObject* b) {
        return a == b || Scene::isAncestor(a, b) || Scene::isAncestor(b, a);
    };

    for (GameObject* go : scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        auto* rb = go->get<Rigidbody2D>();
        if (!rb || !rb->enabled)
            continue;
        Component* moverComp = nullptr;
        for (const auto& c : go->components) {
            ColliderShape s;
            if (shapeOf(go, c.get(), s) && !s.trigger) {
                moverComp = c.get();
                break;
            }
        }
        rb->grounded = false;
        if (rb->bodyType == Rigidbody2D::Dynamic) {
            rb->velocity += gravity * rb->gravityScale * dt;
            rb->velocity *= std::max(0.0, 1.0 - rb->drag * dt);
        }
        QPointF delta = rb->velocity * dt;
        if (!moverComp || rb->bodyType == Rigidbody2D::Kinematic) {
            go->setWorldPosition(go->worldPosition() + delta);
            continue;
        }
        auto mover = [&] {
            ColliderShape s;
            shapeOf(go, moverComp, s);
            return s;
        };

        // 推出重疊：沿著法線修正位置與速度
        auto resolve = [&](const ColliderShape& other, QPointF mtv) {
            go->setWorldPosition(go->worldPosition() + mtv);
            double l = len(mtv);
            if (l < 1e-9)
                return;
            QPointF n = mtv / l;
            double vn = QPointF::dotProduct(rb->velocity, n);
            if (vn < 0) {
                double bounce = (-vn * rb->bounciness) < 30 ? 0 : rb->bounciness;
                rb->velocity -= n * vn * (1 + bounce);
            }
            if (n.y() > 0.6)
                rb->grounded = true;
            addContact(go, other.go, false);
        };

        if (!mover().circle) {
            // 方塊：分軸移動（X 再 Y），對其他方塊做精確的軸向推出
            for (int axis = 0; axis < 2; ++axis) {
                double d = axis == 0 ? delta.x() : delta.y();
                if (d == 0)
                    continue;
                go->setWorldPosition(go->worldPosition() + (axis == 0 ? QPointF(d, 0) : QPointF(0, d)));
                for (const ColliderShape& other : shapes) {
                    if (other.trigger || other.circle || related(go, other.go) || !layersCollide(go, other.go))
                        continue;
                    ColliderShape me = mover();
                    if (!me.box.overlaps(other.box))
                        continue;
                    double push = axis == 0 ? (d > 0 ? other.box.minX - me.box.maxX : other.box.maxX - me.box.minX)
                                            : (d > 0 ? other.box.minY - me.box.maxY : other.box.maxY - me.box.minY);
                    resolve(other, axis == 0 ? QPointF(push, 0) : QPointF(0, push));
                }
            }
        } else {
            go->setWorldPosition(go->worldPosition() + delta);
        }
        // 涉及圓形的碰撞：用最小推出向量（最多疊代幾次）
        for (int iter = 0; iter < 3; ++iter) {
            bool any = false;
            for (const ColliderShape& other : shapes) {
                if (other.trigger || related(go, other.go) || !layersCollide(go, other.go))
                    continue;
                ColliderShape me = mover();
                if (!me.circle && !other.circle)
                    continue;
                QPointF mtv;
                if (penetration(me, other, mtv)) {
                    resolve(other, mtv);
                    any = true;
                }
            }
            if (!any)
                break;
        }
    }

    // Trigger：重疊就算進入（其中一方要有 Rigidbody2D）
    shapes = collectShapes(scene);
    for (const ColliderShape& t : shapes) {
        if (!t.trigger)
            continue;
        for (const ColliderShape& o : shapes) {
            if (o.go == t.go)
                continue;
            if (!t.go->get<Rigidbody2D>() && !o.go->get<Rigidbody2D>())
                continue;
            if (!layersCollide(t.go, o.go))
                continue;
            QPointF mtv;
            if (penetration(t, o, mtv))
                addContact(t.go, o.go, true);
        }
    }

    for (const Key& k : current)
        if (!m_prev.contains(k))
            events.append({k.trigger ? ContactEvent::TriggerEnter : ContactEvent::CollisionEnter, k.a, k.b});
    for (const Key& k : m_prev)
        if (!current.contains(k))
            events.append({k.trigger ? ContactEvent::TriggerExit : ContactEvent::CollisionExit, k.a, k.b});
    m_prev = current;
}

// ------------------------------------------------------------------ 查詢
bool Physics::raycast(Scene* scene, QPointF o, QPointF dir, double maxDist, RaycastHit& hit, GameObject* ignore,
                      bool includeTriggers, int layerMask)
{
    double l = len(dir);
    if (l < 1e-9)
        return false;
    dir /= l;
    double best = maxDist;
    bool found = false;
    for (const ColliderShape& s : collectShapes(scene)) {
        if ((s.trigger && !includeTriggers) || (ignore && (s.go == ignore || Scene::isAncestor(ignore, s.go))))
            continue;
        if (!((layerMask >> s.go->layer) & 1))
            continue;
        double t = -1;
        QPointF normal;
        if (s.circle) {
            QPointF m = o - s.center;
            double b = QPointF::dotProduct(m, dir);
            double c = QPointF::dotProduct(m, m) - s.radius * s.radius;
            if (c > 0 && b > 0)
                continue;
            double disc = b * b - c;
            if (disc < 0)
                continue;
            t = std::max(0.0, -b - std::sqrt(disc));
            QPointF p = o + dir * t - s.center;
            normal = len(p) > 1e-9 ? p / len(p) : QPointF(0, 1);
        } else {
            double tmin = 0, tmax = std::numeric_limits<double>::max();
            QPointF n(0, 0);
            bool miss = false;
            const double lo[2] = {s.box.minX, s.box.minY}, hi[2] = {s.box.maxX, s.box.maxY};
            const double org[2] = {o.x(), o.y()}, d[2] = {dir.x(), dir.y()};
            for (int a = 0; a < 2 && !miss; ++a) {
                if (std::abs(d[a]) < 1e-12) {
                    if (org[a] < lo[a] || org[a] > hi[a])
                        miss = true;
                    continue;
                }
                double t1 = (lo[a] - org[a]) / d[a], t2 = (hi[a] - org[a]) / d[a];
                double sign = -1;
                if (t1 > t2) {
                    std::swap(t1, t2);
                    sign = 1;
                }
                if (t1 > tmin) {
                    tmin = t1;
                    n = a == 0 ? QPointF(sign, 0) : QPointF(0, sign);
                }
                tmax = std::min(tmax, t2);
                if (tmin > tmax)
                    miss = true;
            }
            if (miss)
                continue;
            t = tmin;
            normal = n;
        }
        if (t >= 0 && t <= best) {
            best = t;
            hit.go = s.go;
            hit.distance = t;
            hit.point = o + dir * t;
            hit.normal = normal;
            found = true;
        }
    }
    return found;
}

QList<GameObject*> Physics::overlapPoint(Scene* scene, QPointF p, int layerMask)
{
    return overlapCircle(scene, p, 0.0001, layerMask);
}

QList<GameObject*> Physics::overlapCircle(Scene* scene, QPointF c, double r, int layerMask)
{
    ColliderShape probe;
    probe.circle = true;
    probe.center = c;
    probe.radius = r;
    probe.box = {c.x() - r, c.y() - r, c.x() + r, c.y() + r};
    QList<GameObject*> out;
    for (const ColliderShape& s : collectShapes(scene)) {
        QPointF mtv;
        if (((layerMask >> s.go->layer) & 1) && !out.contains(s.go) && penetration(probe, s, mtv))
            out.append(s.go);
    }
    return out;
}
