#include "Components.h"
#include "GameObject.h"
#include "Project.h"
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJSEngine>
#include <QJSValueIterator>
#include <QJsonArray>
#include <QMap>
#include <climits>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

static constexpr double M_PI_VALUE = 3.14159265358979323846;

QList<Property> Transform::properties()
{
    return {
        Prop::vec2("position", "Position", &position),
        Prop::real("rotation", "Rotation", &rotation, 1.0),
        Prop::vec2("scale", "Scale", &scale, 0.1),
        // 腳本方便用：this.transform.x / this.transform.y
        Prop::hidden(Prop::real("x", "X", &position.rx())),
        Prop::hidden(Prop::real("y", "Y", &position.ry())),
    };
}

QList<Property> SpriteRenderer::properties()
{
    return {
        Prop::enumeration("shape", "Shape", &shape, {"Rectangle", "Ellipse", "Triangle"}),
        Prop::asset("image", "Image", &image, "image"),
        Prop::color("color", "Color", &color),
        Prop::vec2("size", "Size", &size),
        Prop::boolean("flipX", "Flip X", &flipX),
        Prop::boolean("flipY", "Flip Y", &flipY),
        Prop::integer("sortingOrder", "Sorting Order", &sortingOrder),
        Prop::integer("columns", "Sheet Columns", &columns, 1, 256),
        Prop::integer("rows", "Sheet Rows", &rows, 1, 256),
        Prop::integer("frame", "Frame", &frame, 0, 65535),
        Prop::boolean("screenSpace", "Screen Space (UI)", &screenSpace),
    };
}

QRect SpriteRenderer::sourceRect(const QPixmap& pm) const
{
    int c = std::max(1, columns), r = std::max(1, rows);
    if (c == 1 && r == 1)
        return pm.rect();
    int w = pm.width() / c, h = pm.height() / r;
    int f = std::clamp(frame, 0, c * r - 1);
    return QRect((f % c) * w, (f / c) * h, w, h);
}

// ---------------------------------------------------------------- SpriteAnimator
QList<Property> SpriteAnimator::properties()
{
    return {
        Prop::text("clips", "Clips", &clips),
        Prop::text("clip", "Clip", &clip),
        Prop::real("fps", "FPS", &fps, 1, 0, 240),
        Prop::boolean("loop", "Loop", &loop),
        Prop::boolean("playing", "Playing", &playing),
    };
}

QPair<int, int> SpriteAnimator::range(const QString& name, int total) const
{
    if (!name.isEmpty()) {
        for (const QString& part : clips.split(',', Qt::SkipEmptyParts)) {
            QString key = part.section(':', 0, 0).trimmed();
            if (key.compare(name, Qt::CaseInsensitive) != 0)
                continue;
            QString val = part.section(':', 1).trimmed();
            int a = val.section('-', 0, 0).trimmed().toInt();
            int b = val.contains('-') ? val.section('-', 1).trimmed().toInt() : a;
            return {std::clamp(a, 0, total - 1), std::clamp(std::max(a, b), 0, total - 1)};
        }
    }
    return {0, total - 1};
}

void SpriteAnimator::advance(double dt)
{
    auto* sr = gameObject ? gameObject->get<SpriteRenderer>() : nullptr;
    if (!sr)
        return;
    if (clip != activeClip) {   // 切換 clip → 從頭播
        activeClip = clip;
        time = 0;
    }
    if (playing)
        time += dt;
    auto [a, b] = range(activeClip, sr->frameCount());
    int frames = b - a + 1;
    int idx = int(time * fps);
    idx = loop ? idx % frames : std::min(idx, frames - 1);
    sr->frame = a + idx;
}

// ---------------------------------------------------------------- UIButton
QList<Property> UIButton::properties()
{
    return {
        Prop::text("text", "Text", &text),
        Prop::vec2("size", "Size", &size),
        Prop::real("fontSize", "Font Size", &fontSize, 1, 1, 500),
        Prop::color("textColor", "Text Color", &textColor),
        Prop::color("normalColor", "Normal Color", &normalColor),
        Prop::color("hoverColor", "Hover Color", &hoverColor),
        Prop::color("pressedColor", "Pressed Color", &pressedColor),
        Prop::real("cornerRadius", "Corner Radius", &cornerRadius, 1, 0, 200),
        Prop::text("target", "On Click Target", &target),
        Prop::text("method", "On Click Method", &method),
        Prop::boolean("interactable", "Interactable", &interactable),
        Prop::integer("sortingOrder", "Sorting Order", &sortingOrder),
    };
}

QList<Property> TextRenderer::properties()
{
    return {
        Prop::text("text", "Text", &text),
        Prop::real("fontSize", "Font Size", &fontSize, 1.0, 1, 1000),
        Prop::color("color", "Color", &color),
        Prop::enumeration("alignment", "Alignment", &alignment, {"Left", "Center", "Right"}),
        Prop::boolean("bold", "Bold", &bold),
        Prop::boolean("screenSpace", "Screen Space (UI)", &screenSpace),
        Prop::integer("sortingOrder", "Sorting Order", &sortingOrder),
    };
}

QList<Property> Rigidbody2D::properties()
{
    Property grounded = Prop::hidden(Prop::boolean("isGrounded", "Grounded", &this->grounded));
    grounded.readOnly = true;
    return {
        Prop::enumeration("bodyType", "Body Type", &bodyType, {"Dynamic", "Kinematic"}),
        Prop::real("mass", "Mass", &mass, 0.1, 0.001, 1e6),
        Prop::real("gravityScale", "Gravity Scale", &gravityScale, 0.1),
        Prop::real("drag", "Linear Drag", &drag, 0.1, 0, 1000),
        Prop::real("bounciness", "Bounciness", &bounciness, 0.05, 0, 1),
        Prop::vec2("velocity", "Velocity", &velocity),
        Prop::hidden(Prop::real("vx", "VX", &velocity.rx())),
        Prop::hidden(Prop::real("vy", "VY", &velocity.ry())),
        grounded,
    };
}

QList<Property> BoxCollider2D::properties()
{
    return {
        Prop::vec2("size", "Size", &size),
        Prop::vec2("offset", "Offset", &offset),
        Prop::boolean("isTrigger", "Is Trigger", &isTrigger),
    };
}

void BoxCollider2D::onAddedInEditor()
{
    if (!gameObject)
        return;
    if (auto* sr = gameObject->get<SpriteRenderer>())
        size = sr->size;
}

QList<Property> CircleCollider2D::properties()
{
    return {
        Prop::real("radius", "Radius", &radius, 1, 0, 1e6),
        Prop::vec2("offset", "Offset", &offset),
        Prop::boolean("isTrigger", "Is Trigger", &isTrigger),
    };
}

void CircleCollider2D::onAddedInEditor()
{
    if (!gameObject)
        return;
    if (auto* sr = gameObject->get<SpriteRenderer>())
        radius = std::max(sr->size.x(), sr->size.y()) / 2;
}

// ---------------------------------------------------------------- ParticleSystem
QList<Property> ParticleSystem::properties()
{
    Property emitNow = Prop::hidden(Prop::integer("emit", "Emit", &pendingEmit));
    int* pending = &pendingEmit;
    emitNow.set = [pending](const QVariant& v) { *pending += std::max(0, v.toInt()); };
    return {
        Prop::boolean("emitting", "Emitting", &emitting),
        Prop::real("rate", "Rate / sec", &rate, 1, 0, 10000),
        Prop::integer("burst", "Burst", &burst, 0, 10000),
        Prop::real("duration", "Duration (0=∞)", &duration, 0.1, 0, 1e6),
        Prop::integer("maxParticles", "Max Particles", &maxParticles, 1, 20000),
        Prop::real("lifetime", "Lifetime", &lifetime, 0.1, 0.01, 100),
        Prop::real("speed", "Speed", &speed, 5, 0, 1e5),
        Prop::real("speedRandom", "Speed Random", &speedRandom, 0.05, 0, 1),
        Prop::real("direction", "Direction", &direction, 5),
        Prop::real("spread", "Spread", &spread, 5, 0, 360),
        Prop::real("gravityScale", "Gravity Scale", &gravityScale, 0.1),
        Prop::real("startSize", "Start Size", &startSize, 1, 0, 1000),
        Prop::real("endSize", "End Size", &endSize, 1, 0, 1000),
        Prop::color("startColor", "Start Color", &startColor),
        Prop::color("endColor", "End Color", &endColor),
        Prop::enumeration("shape", "Shape", &shape, {"Circle", "Square"}),
        Prop::real("emitRadius", "Emit Radius", &emitRadius, 1, 0, 1e5),
        Prop::integer("sortingOrder", "Sorting Order", &sortingOrder),
        emitNow,
    };
}

void ParticleSystem::emitParticles(int count, const QPointF& origin)
{
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < count && int(particles.size()) < maxParticles; ++i) {
        double ang = (direction + (rng->generateDouble() - 0.5) * spread) * M_PI_VALUE / 180.0;
        double spd = speed * (1.0 - speedRandom * rng->generateDouble());
        Particle p;
        double ra = rng->generateDouble() * 2 * M_PI_VALUE, rr = emitRadius * std::sqrt(rng->generateDouble());
        p.pos = origin + QPointF(std::cos(ra) * rr, std::sin(ra) * rr);
        p.vel = QPointF(std::cos(ang) * spd, std::sin(ang) * spd);
        p.life = lifetime * (0.75 + 0.5 * rng->generateDouble());
        particles.push_back(p);
    }
}

void ParticleSystem::simulate(double dt, const QPointF& origin, const QPointF& gravity)
{
    elapsed += dt;
    if (!burstDone) {
        burstDone = true;
        emitParticles(burst, origin);
    }
    if (pendingEmit > 0) {
        emitParticles(pendingEmit, origin);
        pendingEmit = 0;
    }
    bool active = emitting && (duration <= 0 || elapsed < duration);
    if (active && rate > 0) {
        emitAccum += rate * dt;
        int n = int(emitAccum);
        emitAccum -= n;
        emitParticles(n, origin);
    }
    for (Particle& p : particles) {
        p.vel += gravity * gravityScale * dt;
        p.pos += p.vel * dt;
        p.age += dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.age >= p.life; }),
                    particles.end());
}

void ParticleSystem::reset()
{
    particles.clear();
    emitAccum = 0;
    elapsed = 0;
    burstDone = false;
    pendingEmit = 0;
}

// ---------------------------------------------------------------- AudioSource
QList<Property> AudioSource::properties()
{
    return {
        Prop::asset("clip", "Clip", &clip, "audio"),
        Prop::real("volume", "Volume", &volume, 0.05, 0, 1),
        Prop::boolean("loop", "Loop", &loop),
        Prop::boolean("playOnStart", "Play On Start", &playOnStart),
        Prop::hidden(Prop::boolean("play", "Play", &requestPlay)),
        Prop::hidden(Prop::boolean("stop", "Stop", &requestStop)),
    };
}

QList<Property> Camera::properties()
{
    return {
        Prop::color("background", "Background", &background),
        Prop::real("zoom", "Zoom", &zoom, 0.1, 0.05, 50),
        Prop::boolean("lighting", "2D Lighting", &lighting),
        Prop::color("ambient", "Ambient Light", &ambient),
    };
}

// ---------------------------------------------------------------- Light2D
QList<Property> Light2D::properties()
{
    return {
        Prop::color("color", "Color", &color),
        Prop::real("radius", "Radius", &radius, 5, 0, 1e5),
        Prop::real("intensity", "Intensity", &intensity, 0.05, 0, 10),
        Prop::real("flicker", "Flicker", &flicker, 0.05, 0, 1),
    };
}

// ---------------------------------------------------------------- Tilemap
QList<Property> Tilemap::properties()
{
    return {
        Prop::asset("tileset", "Tileset", &tileset, "image"),
        Prop::integer("tileWidth", "Tile Width (px)", &tileWidth, 1, 4096),
        Prop::integer("tileHeight", "Tile Height (px)", &tileHeight, 1, 4096),
        Prop::vec2("cellSize", "Cell Size", &cellSize),
        Prop::boolean("collision", "Collision", &collision),
        Prop::text("solidTiles", "Solid Tiles", &solidTiles),
        Prop::integer("sortingOrder", "Sorting Order", &sortingOrder),
    };
}

QJsonObject Tilemap::toJson()
{
    QJsonObject o = Component::toJson();
    // 以 [x, y, tile] 三元組儲存，依座標排序讓檔案穩定（方便 git diff）
    QList<QPoint> keys = cells.keys();
    std::sort(keys.begin(), keys.end(), [](const QPoint& a, const QPoint& b) {
        return a.y() != b.y() ? a.y() > b.y() : a.x() < b.x();
    });
    QJsonArray arr;
    for (const QPoint& k : keys)
        arr.append(QJsonArray{k.x(), k.y(), cells.value(k)});
    o["cells"] = arr;
    return o;
}

void Tilemap::fromJson(const QJsonObject& o)
{
    Component::fromJson(o);
    cells.clear();
    for (const QJsonValue& v : o.value("cells").toArray()) {
        QJsonArray t = v.toArray();
        if (t.size() >= 3)
            cells.insert(QPoint(t[0].toInt(), t[1].toInt()), t[2].toInt());
    }
    m_dirty = true;
}

void Tilemap::setTile(const QPoint& cell, int tile)
{
    if (tile < 0)
        cells.remove(cell);
    else
        cells.insert(cell, tile);
    m_dirty = true;
}

bool Tilemap::isSolid(int tile) const
{
    if (solidTiles.trimmed().isEmpty())
        return true;
    for (const QString& part : solidTiles.split(',', Qt::SkipEmptyParts)) {
        QString p = part.trimmed();
        int a = p.section('-', 0, 0).toInt();
        int b = p.contains('-') ? p.section('-', 1).toInt() : a;
        if (tile >= a && tile <= b)
            return true;
    }
    return false;
}

QRect Tilemap::sourceRect(const QPixmap& sheet, int tile) const
{
    int cols = columns(sheet);
    return QRect((tile % cols) * tileWidth, (tile / cols) * tileHeight, tileWidth, tileHeight);
}

QRectF Tilemap::cellRect(const QPoint& c) const
{
    return QRectF(c.x() * cellSize.x(), c.y() * cellSize.y(), cellSize.x(), cellSize.y());
}

QPoint Tilemap::cellAt(const QPointF& local) const
{
    double w = std::max(1e-6, cellSize.x()), h = std::max(1e-6, cellSize.y());
    return QPoint(int(std::floor(local.x() / w)), int(std::floor(local.y() / h)));
}

QRect Tilemap::bounds() const
{
    QRect r;
    for (auto it = cells.constBegin(); it != cells.constEnd(); ++it)
        r = r.isNull() ? QRect(it.key(), QSize(1, 1)) : r.united(QRect(it.key(), QSize(1, 1)));
    return r;
}

// 把實心格子合併成較少的矩形：先合併同一列的連續格，再合併上下相同寬度的列
const QList<QRectF>& Tilemap::solidRects()
{
    if (!m_dirty && m_cachedSolidSpec == solidTiles && m_cachedCellSize == cellSize)
        return m_solidCache;
    m_dirty = false;
    m_cachedSolidSpec = solidTiles;
    m_cachedCellSize = cellSize;
    m_solidCache.clear();

    QMap<int, QList<int>> rows;   // y → 排序後的 x
    for (auto it = cells.constBegin(); it != cells.constEnd(); ++it)
        if (isSolid(it.value()))
            rows[it.key().y()].append(it.key().x());
    struct Run { int x0, x1, y0, y1; };
    QList<Run> open, done;
    int prevY = INT_MIN;
    for (auto it = rows.begin(); it != rows.end(); ++it) {
        int y = it.key();
        QList<int>& xs = it.value();
        std::sort(xs.begin(), xs.end());
        QList<QPair<int, int>> runs;
        for (int x : xs) {
            if (!runs.isEmpty() && runs.last().second == x - 1)
                runs.last().second = x;
            else
                runs.append({x, x});
        }
        QList<Run> next;
        for (const auto& r : runs) {
            bool merged = false;
            if (prevY == y - 1) {
                for (int i = 0; i < open.size(); ++i) {
                    if (open[i].x0 == r.first && open[i].x1 == r.second) {
                        Run m = open.takeAt(i);
                        m.y1 = y;
                        next.append(m);
                        merged = true;
                        break;
                    }
                }
            }
            if (!merged)
                next.append({r.first, r.second, y, y});
        }
        done += open;
        open = next;
        prevY = y;
    }
    done += open;
    for (const Run& r : done)
        m_solidCache.append(QRectF(r.x0 * cellSize.x(), r.y0 * cellSize.y(), (r.x1 - r.x0 + 1) * cellSize.x(),
                                   (r.y1 - r.y0 + 1) * cellSize.y()));
    return m_solidCache;
}

// ---------------------------------------------------------------- Script
QString ScriptComponent::wrapSource(const QString& code)
{
    QString body = code.trimmed();
    while (body.endsWith(';'))
        body.chop(1);
    // 第 0 行是包裝，使用者的第 1 行仍是第 1 行（錯誤訊息行號才會對）
    return "(function(){ return (\n" + body + "\n); })()";
}

QList<QPair<QString, QVariant>> ScriptComponent::discoverFields(const QString& relPath)
{
    struct Cached {
        QDateTime mtime;
        QList<QPair<QString, QVariant>> fields;
    };
    static QHash<QString, Cached> cache;

    QList<QPair<QString, QVariant>> result;
    Project* project = Project::current();
    if (!project || relPath.isEmpty())
        return result;
    QString abs = project->assetAbs(relPath);
    QFileInfo info(abs);
    if (!info.exists())
        return result;
    auto it = cache.find(abs);
    if (it != cache.end() && it->mtime == info.lastModified())
        return it->fields;

    QFile f(abs);
    if (f.open(QIODevice::ReadOnly)) {
        static QJSEngine* probe = new QJSEngine;   // 只用來讀欄位，不執行任何方法
        QJSValue v = probe->evaluate(wrapSource(QString::fromUtf8(f.readAll())), abs, 0);
        if (v.isObject() && !v.isError()) {
            QJSValueIterator iter(v);
            while (iter.hasNext()) {
                iter.next();
                QJSValue val = iter.value();
                if (val.isNumber() || val.isBool() || val.isString())
                    result.append({iter.name(), val.toVariant()});
            }
        }
    }
    cache[abs] = {info.lastModified(), result};
    return result;
}

QList<Property> ScriptComponent::properties()
{
    QList<Property> list;
    list << Prop::asset("script", "Script", &script, "script");
    for (const auto& field : discoverFields(script)) {
        Property p;
        p.name = field.first;
        p.label = field.first;
        QVariant def = field.second;
        if (def.typeId() == QMetaType::Bool)
            p.type = PropType::Bool;
        else if (def.typeId() == QMetaType::QString)
            p.type = PropType::String;
        else {
            p.type = PropType::Float;
            p.step = 1.0;
        }
        p.serialize = false;  // 由 toJson 的 fields 負責
        QString key = field.first;
        QVariantMap* map = &fields;
        p.get = [map, key, def] { return map->value(key, def); };
        p.set = [map, key](const QVariant& v) { (*map)[key] = v; };
        list << p;
    }
    return list;
}

QJsonObject ScriptComponent::toJson()
{
    QJsonObject o;
    o["type"] = typeName();
    o["enabled"] = enabled;
    o["script"] = script;
    o["fields"] = QJsonObject::fromVariantMap(fields);
    return o;
}

void ScriptComponent::fromJson(const QJsonObject& o)
{
    enabled = o.value("enabled").toBool(true);
    script = o.value("script").toString();
    fields = o.value("fields").toObject().toVariantMap();
}
