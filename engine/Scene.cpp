#include "Scene.h"
#include "Log.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>
#include <functional>

Scene::~Scene()
{
    clear();
}

GameObject* Scene::createObject(const QString& name, GameObject* parent, int index, quint64 id)
{
    if (id == 0 || findById(id))
        id = m_nextId;
    m_nextId = std::max(m_nextId, id + 1);
    auto go = std::make_unique<GameObject>(id, name);
    go->scene = this;
    GameObject* raw = go.get();
    m_objects.push_back(std::move(go));
    attach(raw, parent, index);
    return raw;
}

QList<GameObject*>& Scene::siblingsOf(GameObject* go)
{
    return go->parent ? go->parent->children : m_roots;
}

void Scene::attach(GameObject* go, GameObject* parent, int index)
{
    QList<GameObject*>& list = parent ? parent->children : m_roots;
    if (index < 0 || index > list.size())
        index = list.size();
    list.insert(index, go);
    go->parent = parent;
}

void Scene::detach(GameObject* go)
{
    siblingsOf(go).removeOne(go);
    go->parent = nullptr;
}

void Scene::destroyObject(GameObject* go)
{
    if (!go)
        return;
    while (!go->children.isEmpty())
        destroyObject(go->children.last());
    detach(go);
    auto it = std::find_if(m_objects.begin(), m_objects.end(),
                           [go](const std::unique_ptr<GameObject>& p) { return p.get() == go; });
    if (it != m_objects.end())
        m_objects.erase(it);
}

bool Scene::isAncestor(const GameObject* ancestor, const GameObject* node)
{
    for (const GameObject* p = node ? node->parent : nullptr; p; p = p->parent)
        if (p == ancestor)
            return true;
    return false;
}

void Scene::setParent(GameObject* go, GameObject* newParent, int index, bool keepWorld)
{
    if (!go || newParent == go || (newParent && isAncestor(go, newParent)))
        return;
    QPointF wp = go->worldPosition();
    double wr = go->worldRotation();
    QPointF ws = go->worldScale();

    int oldIndex = siblingsOf(go).indexOf(go);
    if (go->parent == newParent && index > oldIndex)
        --index;
    detach(go);
    attach(go, newParent, index);

    if (keepWorld) {
        double pr = newParent ? newParent->worldRotation() : 0.0;
        QPointF ps = newParent ? newParent->worldScale() : QPointF(1, 1);
        auto safeDiv = [](double a, double b) { return std::abs(b) < 1e-9 ? a : a / b; };
        go->transform()->rotation = wr - pr;
        go->transform()->scale = QPointF(safeDiv(ws.x(), ps.x()), safeDiv(ws.y(), ps.y()));
        go->setWorldPosition(wp);
    }
}

GameObject* Scene::instantiateFromJson(const QJsonObject& o, GameObject* parent, bool keepIds, int index)
{
    quint64 id = keepIds ? quint64(o.value("id").toDouble()) : 0;
    GameObject* go = createObject(o.value("name").toString("GameObject"), parent, index, id);
    go->tag = o.value("tag").toString();
    go->active = o.value("active").toBool(true);
    go->prefab = o.value("prefab").toString();
    go->layer = std::clamp(o.value("layer").toInt(0), 0, 7);
    for (const QJsonValue& cv : o.value("components").toArray()) {
        QJsonObject co = cv.toObject();
        QString type = co.value("type").toString();
        if (type == "Transform") {
            go->transform()->fromJson(co);
            continue;
        }
        auto comp = ComponentRegistry::create(type);
        if (!comp) {
            Log::warn(QString("未知的元件類型：%1（物件 %2）").arg(type, go->name));
            continue;
        }
        Component* c = go->addComponent(std::move(comp));
        if (c)
            c->fromJson(co);
    }
    for (const QJsonValue& kv : o.value("children").toArray())
        instantiateFromJson(kv.toObject(), go, keepIds);
    return go;
}

GameObject* Scene::duplicate(GameObject* go)
{
    if (!go)
        return nullptr;
    int index = siblingsOf(go).indexOf(go) + 1;
    return instantiateFromJson(go->toJson(), go->parent, false, index);
}

void Scene::clear()
{
    m_roots.clear();
    m_objects.clear();
    m_nextId = 1;
}

GameObject* Scene::findById(quint64 id) const
{
    for (const auto& go : m_objects)
        if (go->id == id)
            return go.get();
    return nullptr;
}

GameObject* Scene::find(const QString& name) const
{
    for (GameObject* go : allInOrder())
        if (go->name == name)
            return go;
    return nullptr;
}

QList<GameObject*> Scene::findAllWithTag(const QString& tag) const
{
    QList<GameObject*> out;
    for (GameObject* go : allInOrder())
        if (go->tag == tag)
            out << go;
    return out;
}

QList<GameObject*> Scene::allInOrder() const
{
    QList<GameObject*> out;
    std::function<void(GameObject*)> visit = [&](GameObject* go) {
        out << go;
        for (GameObject* c : go->children)
            visit(c);
    };
    for (GameObject* r : m_roots)
        visit(r);
    return out;
}

QJsonObject Scene::toJson() const
{
    QJsonObject o;
    o["name"] = name;
    QJsonArray objs;
    for (GameObject* r : m_roots)
        objs.append(r->toJson());
    o["objects"] = objs;
    return o;
}

bool Scene::fromJson(const QJsonObject& o)
{
    clear();
    name = o.value("name").toString("Untitled");
    for (const QJsonValue& v : o.value("objects").toArray())
        instantiateFromJson(v.toObject(), nullptr, true);
    return true;
}

bool Scene::save(const QString& path) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        Log::error("無法寫入場景檔：" + path);
        return false;
    }
    f.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return true;
}

bool Scene::load(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        Log::error("找不到場景檔：" + path);
        return false;
    }
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError) {
        Log::error(QString("場景檔格式錯誤 %1：%2").arg(path, err.errorString()));
        return false;
    }
    return fromJson(doc.object());
}
