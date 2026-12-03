#include "Prefab.h"
#include "Log.h"
#include "Project.h"
#include "Scene.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>

namespace {
struct Cached {
    QDateTime mtime;
    QJsonObject json;
};
QHash<QString, Cached>& cache()
{
    static QHash<QString, Cached> c;
    return c;
}
}

bool Prefab::isPrefabPath(const QString& s) { return s.endsWith(".prefab", Qt::CaseInsensitive); }

QJsonObject Prefab::load(const QString& relPath)
{
    Project* p = Project::current();
    if (!p)
        return {};
    QString abs = p->assetAbs(relPath);
    QFileInfo fi(abs);
    if (!fi.exists()) {
        Log::error("找不到 prefab：" + relPath);
        return {};
    }
    auto it = cache().find(abs);
    if (it != cache().end() && it->mtime == fi.lastModified())
        return it->json;
    QFile f(abs);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    cache()[abs] = {fi.lastModified(), o};
    return o;
}

bool Prefab::save(const QString& relPath, GameObject* go)
{
    Project* p = Project::current();
    if (!p || !go)
        return false;
    QString abs = p->assetAbs(relPath);
    QDir().mkpath(QFileInfo(abs).absolutePath());
    QJsonObject o = go->toJson();
    o.remove("prefab");
    QFile f(abs);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        Log::error("無法寫入 prefab：" + abs);
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    f.close();
    cache().remove(abs);
    go->prefab = relPath;
    return true;
}

GameObject* Prefab::instantiate(Scene* scene, const QString& relPath, GameObject* parent, int index)
{
    QJsonObject o = load(relPath);
    if (o.isEmpty())
        return nullptr;
    GameObject* go = scene->instantiateFromJson(o, parent, false, index);
    go->prefab = relPath;
    return go;
}

void Prefab::clearCache() { cache().clear(); }
