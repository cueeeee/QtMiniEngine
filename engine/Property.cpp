#include "Property.h"
#include <QJsonArray>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

namespace Prop {

static Property base(const QString& name, const QString& label, PropType t)
{
    Property p;
    p.name = name;
    p.label = label;
    p.type = t;
    return p;
}

Property real(const QString& name, const QString& label, double* v, double step, double mn, double mx)
{
    Property p = base(name, label, PropType::Float);
    p.step = step;
    p.minimum = mn;
    p.maximum = mx;
    p.get = [v] { return QVariant(*v); };
    p.set = [v, mn, mx](const QVariant& x) { *v = std::clamp(x.toDouble(), mn, mx); };
    return p;
}

Property integer(const QString& name, const QString& label, int* v, int mn, int mx)
{
    Property p = base(name, label, PropType::Int);
    p.minimum = mn;
    p.maximum = mx;
    p.get = [v] { return QVariant(*v); };
    p.set = [v, mn, mx](const QVariant& x) { *v = std::clamp(x.toInt(), mn, mx); };
    return p;
}

Property boolean(const QString& name, const QString& label, bool* v)
{
    Property p = base(name, label, PropType::Bool);
    p.get = [v] { return QVariant(*v); };
    p.set = [v](const QVariant& x) { *v = x.toBool(); };
    return p;
}

Property text(const QString& name, const QString& label, QString* v)
{
    Property p = base(name, label, PropType::String);
    p.get = [v] { return QVariant(*v); };
    p.set = [v](const QVariant& x) { *v = x.toString(); };
    return p;
}

Property color(const QString& name, const QString& label, QColor* v)
{
    Property p = base(name, label, PropType::Color);
    p.get = [v] { return QVariant::fromValue(*v); };
    p.set = [v](const QVariant& x) { *v = x.value<QColor>(); };
    return p;
}

Property vec2(const QString& name, const QString& label, QPointF* v, double step)
{
    Property p = base(name, label, PropType::Vec2);
    p.step = step;
    p.get = [v] { return QVariant(*v); };
    p.set = [v](const QVariant& x) { *v = x.toPointF(); };
    return p;
}

Property enumeration(const QString& name, const QString& label, int* v, const QStringList& names)
{
    Property p = base(name, label, PropType::Enum);
    p.enumNames = names;
    int count = names.size();
    p.get = [v] { return QVariant(*v); };
    p.set = [v, count](const QVariant& x) { *v = std::clamp(x.toInt(), 0, std::max(0, count - 1)); };
    return p;
}

Property asset(const QString& name, const QString& label, QString* v, const QString& kind)
{
    Property p = base(name, label, PropType::Asset);
    p.assetKind = kind;
    p.get = [v] { return QVariant(*v); };
    p.set = [v](const QVariant& x) { *v = x.toString(); };
    return p;
}

Property hidden(Property p)
{
    p.serialize = false;
    p.inspector = false;
    return p;
}

static QPointF toPoint(const QVariant& v)
{
    if (v.typeId() == QMetaType::QPointF || v.typeId() == QMetaType::QPoint)
        return v.toPointF();
    if (v.typeId() == QMetaType::QVariantMap) {
        QVariantMap m = v.toMap();
        return QPointF(m.value("x").toDouble(), m.value("y").toDouble());
    }
    if (v.typeId() == QMetaType::QVariantList) {
        QVariantList l = v.toList();
        if (l.size() >= 2)
            return QPointF(l[0].toDouble(), l[1].toDouble());
    }
    return QPointF();
}

QVariant normalize(const Property& p, const QVariant& v)
{
    switch (p.type) {
    case PropType::Float: return v.toDouble();
    case PropType::Int: return int(std::lround(v.toDouble()));
    case PropType::Bool: return v.toBool();
    case PropType::String:
    case PropType::Asset: return v.toString();
    case PropType::Color:
        if (v.typeId() == QMetaType::QColor)
            return v;
        return QVariant::fromValue(QColor(v.toString()));
    case PropType::Vec2: return toPoint(v);
    case PropType::Enum:
        if (v.typeId() == QMetaType::QString) {
            QString s = v.toString();
            for (int i = 0; i < p.enumNames.size(); ++i)
                if (p.enumNames[i].compare(s, Qt::CaseInsensitive) == 0)
                    return i;
            return 0;
        }
        return v.toInt();
    }
    return v;
}

QVariant toScriptFriendly(const Property& p, const QVariant& v)
{
    switch (p.type) {
    case PropType::Color: {
        QColor c = v.value<QColor>();
        return c.alpha() == 255 ? c.name(QColor::HexRgb) : c.name(QColor::HexArgb);
    }
    case PropType::Vec2: {
        QPointF pt = v.toPointF();
        QVariantMap m;
        m["x"] = pt.x();
        m["y"] = pt.y();
        return m;
    }
    case PropType::Enum: {
        int i = v.toInt();
        return (i >= 0 && i < p.enumNames.size()) ? QVariant(p.enumNames[i]) : QVariant(i);
    }
    default: return v;
    }
}

QJsonValue toJson(const Property& p, const QVariant& v)
{
    switch (p.type) {
    case PropType::Float: return v.toDouble();
    case PropType::Int: return v.toInt();
    case PropType::Bool: return v.toBool();
    case PropType::String:
    case PropType::Asset: return v.toString();
    case PropType::Color: return toScriptFriendly(p, v).toString();
    case PropType::Vec2: {
        QPointF pt = v.toPointF();
        return QJsonArray{pt.x(), pt.y()};
    }
    case PropType::Enum: return toScriptFriendly(p, v).toString();
    }
    return QJsonValue();
}

QVariant fromJson(const Property& p, const QJsonValue& j)
{
    if (p.type == PropType::Vec2 && j.isArray()) {
        QJsonArray a = j.toArray();
        return QPointF(a.at(0).toDouble(), a.at(1).toDouble());
    }
    return normalize(p, j.toVariant());
}

} // namespace Prop
