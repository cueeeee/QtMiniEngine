#pragma once
// Component —— 所有元件的基底類別（對應 Unity 的 Component / MonoBehaviour）
#include "Property.h"
#include <QJsonObject>
#include <QList>
#include <functional>
#include <memory>

class GameObject;

class Component {
public:
    virtual ~Component() = default;

    virtual QString typeName() const = 0;
    virtual QList<Property> properties() = 0;
    virtual bool removable() const { return true; }
    virtual bool allowMultiple() const { return false; }
    virtual void onAddedInEditor() {}            // 在編輯器新增時初始化預設值

    virtual QJsonObject toJson();
    virtual void fromJson(const QJsonObject& o);

    bool findProperty(const QString& name, Property* out);
    QVariant getProperty(const QString& name);
    bool setProperty(const QString& name, const QVariant& value);

    GameObject* gameObject = nullptr;
    bool enabled = true;
};

// 元件工廠：用名字建立元件（讀檔、Add Component 選單、腳本 addComponent 都會用到）
class ComponentRegistry {
public:
    using Factory = std::function<std::unique_ptr<Component>()>;
    static void registerType(const QString& name, Factory f, bool addable = true);
    static std::unique_ptr<Component> create(const QString& name);
    static QStringList addableTypes();
    static void registerBuiltins();
};
