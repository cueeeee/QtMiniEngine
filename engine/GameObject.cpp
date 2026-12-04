#include "GameObject.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>

GameObject::GameObject(quint64 id_, const QString& name_)
    : id(id_), name(name_)
{
    addComponent(std::make_unique<Transform>());
}

GameObject::~GameObject() = default;

Transform* GameObject::transform() const
{
    return static_cast<Transform*>(components.front().get());
}

Component* GameObject::addComponent(std::unique_ptr<Component> c)
{
    if (!c)
        return nullptr;
    if (!c->allowMultiple() && getComponent(c->typeName()))
        return nullptr;
    c->gameObject = this;
    components.push_back(std::move(c));
    return components.back().get();
}

Component* GameObject::addComponent(const QString& type)
{
    return addComponent(ComponentRegistry::create(type));
}

Component* GameObject::getComponent(const QString& type) const
{
    for (const auto& c : components)
        if (c->typeName() == type)
            return c.get();
    return nullptr;
}

bool GameObject::removeComponent(Component* c)
{
    if (!c || !c->removable())
        return false;
    auto it = std::find_if(components.begin(), components.end(),
                           [c](const std::unique_ptr<Component>& p) { return p.get() == c; });
    if (it == components.end())
        return false;
    components.erase(it);
    return true;
}

int GameObject::componentIndex(const Component* c) const
{
    for (size_t i = 0; i < components.size(); ++i)
        if (components[i].get() == c)
            return int(i);
    return -1;
}

QTransform GameObject::localMatrix() const
{
    const Transform* t = transform();
    QTransform m;
    m.translate(t->position.x(), t->position.y());
    m.rotate(t->rotation);
    m.scale(t->scale.x(), t->scale.y());
    return m;
}

QTransform GameObject::worldMatrix() const
{
    return parent ? localMatrix() * parent->worldMatrix() : localMatrix();
}

QPointF GameObject::worldPosition() const
{
    return parent ? parent->worldMatrix().map(transform()->position) : transform()->position;
}

void GameObject::setWorldPosition(const QPointF& p)
{
    if (!parent) {
        transform()->position = p;
        return;
    }
    bool ok = false;
    QTransform inv = parent->worldMatrix().inverted(&ok);
    transform()->position = ok ? inv.map(p) : p;
}

double GameObject::worldRotation() const
{
    return transform()->rotation + (parent ? parent->worldRotation() : 0.0);
}

QPointF GameObject::worldScale() const
{
    QPointF s = transform()->scale;
    if (parent) {
        QPointF ps = parent->worldScale();
        s = QPointF(s.x() * ps.x(), s.y() * ps.y());
    }
    return s;
}

bool GameObject::activeInHierarchy() const
{
    return active && (!parent || parent->activeInHierarchy());
}

QJsonObject GameObject::toJson() const
{
    QJsonObject o;
    o["id"] = double(id);
    o["name"] = name;
    if (!tag.isEmpty())
        o["tag"] = tag;
    o["active"] = active;
    if (layer != 0)
        o["layer"] = layer;
    if (!prefab.isEmpty())
        o["prefab"] = prefab;
    QJsonArray comps;
    for (const auto& c : components)
        comps.append(c->toJson());
    o["components"] = comps;
    if (!children.isEmpty()) {
        QJsonArray kids;
        for (GameObject* child : children)
            kids.append(child->toJson());
        o["children"] = kids;
    }
    return o;
}
