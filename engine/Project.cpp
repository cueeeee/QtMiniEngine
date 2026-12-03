#include "Project.h"
#include "Log.h"
#include "Scene.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

static Project* g_current = nullptr;
Project* Project::current() { return g_current; }
void Project::setCurrent(Project* p) { g_current = p; }

bool Project::load(const QString& dir)
{
    QFile f(QDir(dir).filePath("project.json"));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    root = QDir(dir).absolutePath();
    name = o.value("name").toString("My Game");
    startScene = o.value("startScene").toString("Main");
    width = o.value("width").toInt(960);
    height = o.value("height").toInt(540);
    description = o.value("description").toString();
    gravityX = o.value("gravityX").toDouble(0);
    gravityY = o.value("gravityY").toDouble(-980);
    pixelArt = o.value("pixelArt").toBool(false);
    return true;
}

bool Project::save() const
{
    QJsonObject o;
    o["name"] = name;
    o["startScene"] = startScene;
    o["width"] = width;
    o["height"] = height;
    if (!description.isEmpty())
        o["description"] = description;
    o["gravityX"] = gravityX;
    o["gravityY"] = gravityY;
    o["pixelArt"] = pixelArt;
    o["engine"] = "QtMiniEngine 1.0";
    QFile f(projectFile());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    return true;
}

bool Project::create(const QString& dir, const QString& projectName)
{
    QDir d(dir);
    if (!d.mkpath(".") || !d.mkpath("assets/scripts") || !d.mkpath("assets/sprites") || !d.mkpath("assets/prefabs") ||
        !d.mkpath("assets/audio") || !d.mkpath("scenes"))
        return false;
    Project p;
    p.root = d.absolutePath();
    p.name = projectName;
    if (!p.save())
        return false;

    Scene s;
    s.name = "Main";
    GameObject* cam = s.createObject("Main Camera");
    cam->addComponent("Camera");
    return s.save(p.scenePath("Main"));
}

QString Project::assetRel(const QString& abs) const
{
    QString a = QDir::cleanPath(QFileInfo(abs).absoluteFilePath());
    QString base = QDir::cleanPath(assetsDir()) + "/";
    if (!a.startsWith(base))
        return QString();
    return a.mid(base.size());
}

QStringList Project::scenes() const
{
    QStringList out;
    for (const QFileInfo& fi : QDir(scenesDir()).entryInfoList({"*.scene"}, QDir::Files, QDir::Name))
        out << fi.completeBaseName();
    return out;
}

bool Project::isImageFile(const QString& path)
{
    QString s = QFileInfo(path).suffix().toLower();
    return s == "png" || s == "jpg" || s == "jpeg" || s == "bmp" || s == "gif";
}

bool Project::isAudioFile(const QString& path)
{
    QString s = QFileInfo(path).suffix().toLower();
    return s == "wav" || s == "mp3" || s == "ogg" || s == "m4a" || s == "flac";
}

QString Project::kindOf(const QString& path)
{
    if (isImageFile(path)) return "image";
    if (isAudioFile(path)) return "audio";
    QString s = QFileInfo(path).suffix().toLower();
    if (s == "js") return "script";
    if (s == "prefab") return "prefab";
    if (s == "scene") return "scene";
    return QString();
}

QStringList Project::assets(const QString& kind) const
{
    QStringList out;
    QDirIterator it(assetsDir(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString path = it.next();
        if (kindOf(path) == kind)
            out << assetRel(path);
    }
    out.sort();
    return out;
}
