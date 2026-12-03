#pragma once
// Property —— 讓元件把自己的欄位「描述」出來（反射），
// Inspector 自動產生編輯器、場景存檔、JavaScript 腳本存取都靠它。
#include <QColor>
#include <QJsonValue>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <functional>

enum class PropType { Float, Int, Bool, String, Color, Vec2, Enum, Asset };

struct Property {
    QString name;                      // 內部名稱（存檔 / 腳本用）
    QString label;                     // Inspector 顯示名稱
    PropType type = PropType::Float;
    std::function<QVariant()> get;
    std::function<void(const QVariant&)> set;
    QStringList enumNames;             // Enum 選項
    QString assetKind;                 // Asset 類型："image" 或 "script"
    double minimum = -1e9;
    double maximum = 1e9;
    double step = 1.0;
    bool serialize = true;             // 是否寫入場景檔
    bool inspector = true;             // 是否顯示在 Inspector
    bool readOnly = false;
};

namespace Prop {
Property real(const QString& name, const QString& label, double* v, double step = 1.0,
              double mn = -1e9, double mx = 1e9);
Property integer(const QString& name, const QString& label, int* v, int mn = -1000000, int mx = 1000000);
Property boolean(const QString& name, const QString& label, bool* v);
Property text(const QString& name, const QString& label, QString* v);
Property color(const QString& name, const QString& label, QColor* v);
Property vec2(const QString& name, const QString& label, QPointF* v, double step = 1.0);
Property enumeration(const QString& name, const QString& label, int* v, const QStringList& names);
Property asset(const QString& name, const QString& label, QString* v, const QString& kind);
Property hidden(Property p);           // 只給腳本用：不存檔、不顯示

QVariant normalize(const Property& p, const QVariant& v);        // 任意值 → 正規型別
QVariant toScriptFriendly(const Property& p, const QVariant& v); // 正規型別 → JS 友善型別
QJsonValue toJson(const Property& p, const QVariant& v);
QVariant fromJson(const Property& p, const QJsonValue& j);
}
