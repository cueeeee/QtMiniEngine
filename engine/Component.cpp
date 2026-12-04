#include "Component.h"
#include "Components.h"
#include <QMap>

QJsonObject Component::toJson()
{
    QJsonObject o;
    o["type"] = typeName();
    o["enabled"] = enabled;
    for (const Property& p : properties()) {
        if (!p.serialize)
            continue;
        o[p.name] = Prop::toJson(p, p.get());
    }
    return o;
}

void Component::fromJson(const QJsonObject& o)
{
    enabled = o.value("enabled").toBool(true);
    for (const Property& p : properties()) {
        if (!p.serialize || !o.contains(p.name))
            continue;
        p.set(Prop::fromJson(p, o.value(p.name)));
    }
}

bool Component::findProperty(const QString& name, Property* out)
{
    for (const Property& p : properties()) {
        if (p.name == name) {
            if (out)
                *out = p;
            return true;
        }
    }
    return false;
}

QVariant Component::getProperty(const QString& name)
{
    if (name == "enabled")
        return enabled;
    Property p;
    if (!findProperty(name, &p))
        return QVariant();
    return p.get();
}

bool Component::setProperty(const QString& name, const QVariant& value)
{
    if (name == "enabled") {
        enabled = value.toBool();
        return true;
    }
    Property p;
    if (!findProperty(name, &p) || p.readOnly)
        return false;
    p.set(Prop::normalize(p, value));
    return true;
}

// ---------------------------------------------------------------- registry
namespace {
struct Entry {
    ComponentRegistry::Factory factory;
    bool addable;
};
QMap<QString, Entry>& registry()
{
    static QMap<QString, Entry> r;
    return r;
}
QStringList& order()
{
    static QStringList o;
    return o;
}
}

void ComponentRegistry::registerType(const QString& name, Factory f, bool addable)
{
    if (!registry().contains(name))
        order().append(name);
    registry()[name] = {std::move(f), addable};
}

std::unique_ptr<Component> ComponentRegistry::create(const QString& name)
{
    registerBuiltins();
    auto it = registry().find(name);
    if (it == registry().end())
        return nullptr;
    return it->factory();
}

QStringList ComponentRegistry::addableTypes()
{
    registerBuiltins();
    QStringList out;
    for (const QString& n : order())
        if (registry()[n].addable)
            out << n;
    return out;
}

void ComponentRegistry::registerBuiltins()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    registerType("Transform", [] { return std::make_unique<Transform>(); }, false);
    registerType("SpriteRenderer", [] { return std::make_unique<SpriteRenderer>(); });
    registerType("SpriteAnimator", [] { return std::make_unique<SpriteAnimator>(); });
    registerType("TextRenderer", [] { return std::make_unique<TextRenderer>(); });
    registerType("UIButton", [] { return std::make_unique<UIButton>(); });
    registerType("Rigidbody2D", [] { return std::make_unique<Rigidbody2D>(); });
    registerType("BoxCollider2D", [] { return std::make_unique<BoxCollider2D>(); });
    registerType("CircleCollider2D", [] { return std::make_unique<CircleCollider2D>(); });
    registerType("Camera", [] { return std::make_unique<Camera>(); });
    registerType("ParticleSystem", [] { return std::make_unique<ParticleSystem>(); });
    registerType("AudioSource", [] { return std::make_unique<AudioSource>(); });
    registerType("Light2D", [] { return std::make_unique<Light2D>(); });
    registerType("Tilemap", [] { return std::make_unique<Tilemap>(); });
    registerType("Script", [] { return std::make_unique<ScriptComponent>(); });
}
