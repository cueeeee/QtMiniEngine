#pragma once
// ScriptApi —— 暴露給 JavaScript 腳本的物件
//   Input / Debug / Time / Scene / Game 全域物件
//   GameObjectProxy：腳本裡的 this.gameObject、Scene.find(...) 回傳值（外面再包一層 JS 物件）
//   ComponentProxy：元件存取（透過 Property 反射，所以每個元件屬性都能直接讀寫）
#include <QJSValue>
#include <QObject>
#include <QPointer>

class GameRuntime;
class GameObject;
class Component;

class GameObjectProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName)
    Q_PROPERTY(QString tag READ tag WRITE setTag)
    Q_PROPERTY(bool active READ active WRITE setActive)
    Q_PROPERTY(bool alive READ alive)
    Q_PROPERTY(double x READ x WRITE setX)
    Q_PROPERTY(double y READ y WRITE setY)
    Q_PROPERTY(int layer READ layer WRITE setLayer)
public:
    GameObjectProxy(GameRuntime* rt, GameObject* go);
    GameObject* go = nullptr;

    QString name() const;
    void setName(const QString& n);
    QString tag() const;
    void setTag(const QString& t);
    bool active() const;
    void setActive(bool a);
    bool alive() const { return go != nullptr; }
    double x() const;
    void setX(double v);
    double y() const;
    void setY(double v);

    Q_INVOKABLE QJSValue getComponent(const QString& type);
    Q_INVOKABLE QJSValue addComponent(const QString& type);
    Q_INVOKABLE QJSValue getScript(const QString& fileName = QString());
    Q_INVOKABLE QJSValue getParent();
    Q_INVOKABLE QJSValue getScripts();
    int layer() const;
    void setLayer(int l);
    Q_INVOKABLE void destroyObject();   // JS 端叫 destroy()（QObject 已占用 destroy 這個名字）

private:
    GameRuntime* m_rt;
};

class ComponentProxy : public QObject {
    Q_OBJECT
public:
    ComponentProxy(GameRuntime* rt, Component* c) : comp(c), m_rt(rt) {}
    Component* comp = nullptr;
    Q_INVOKABLE QJSValue get(const QString& name);
    Q_INVOKABLE void set(const QString& name, const QJSValue& value);
    Q_INVOKABLE QString type() const;

private:
    GameRuntime* m_rt;
};

class InputApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(double mouseX READ mouseX)
    Q_PROPERTY(double mouseY READ mouseY)
    Q_PROPERTY(double mouseScreenX READ mouseScreenX)
    Q_PROPERTY(double mouseScreenY READ mouseScreenY)
public:
    using QObject::QObject;
    Q_INVOKABLE bool getMouseButtonUp(int b) const;
    double mouseScreenX() const;
    double mouseScreenY() const;
    Q_INVOKABLE bool getKey(const QString& k) const;
    Q_INVOKABLE bool getKeyDown(const QString& k) const;
    Q_INVOKABLE bool getKeyUp(const QString& k) const;
    Q_INVOKABLE bool getMouseButton(int b) const;
    Q_INVOKABLE bool getMouseButtonDown(int b) const;
    Q_INVOKABLE double getAxis(const QString& axis) const;   // "Horizontal" / "Vertical"
    double mouseX() const;
    double mouseY() const;
};

class DebugApi : public QObject {
    Q_OBJECT
public:
    explicit DebugApi(GameRuntime* rt) : m_rt(rt) {}
    Q_INVOKABLE void log(const QJSValue& v) const;
    Q_INVOKABLE void warn(const QJSValue& v) const;
    Q_INVOKABLE void error(const QJSValue& v) const;

private:
    QString str(const QJSValue& v) const;
    GameRuntime* m_rt;
};

class TimeApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(double time READ time)
    Q_PROPERTY(double deltaTime READ deltaTime)
    Q_PROPERTY(double unscaledDeltaTime READ unscaledDeltaTime)
    Q_PROPERTY(double timeScale READ timeScale WRITE setTimeScale)
    Q_PROPERTY(int frameCount READ frameCount)
public:
    explicit TimeApi(GameRuntime* rt) : m_rt(rt) {}
    double time() const;
    double deltaTime() const;
    double unscaledDeltaTime() const;
    double timeScale() const;
    void setTimeScale(double s);
    int frameCount() const;

private:
    GameRuntime* m_rt;
};

class SceneApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name)
public:
    explicit SceneApi(GameRuntime* rt) : m_rt(rt) {}
    QString name() const;
    Q_INVOKABLE QJSValue find(const QString& name);
    Q_INVOKABLE QJSValue findWithTag(const QString& tag);
    Q_INVOKABLE QJSValue findAllWithTag(const QString& tag);
    Q_INVOKABLE QJSValue instantiate(const QJSValue& source, double x, double y);
    Q_INVOKABLE QJSValue create(const QString& name, double x, double y);
    Q_INVOKABLE void destroyObject(const QJSValue& go);
    Q_INVOKABLE void load(const QString& sceneName);
    Q_INVOKABLE void reload();

private:
    GameRuntime* m_rt;
};

class GameApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(double width READ width)
    Q_PROPERTY(double height READ height)
public:
    explicit GameApi(GameRuntime* rt) : m_rt(rt) {}
    double width() const;
    double height() const;
    Q_INVOKABLE void quit();
    Q_INVOKABLE double random(double min, double max) const;

private:
    GameRuntime* m_rt;
};

class PhysicsApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(double gravityX READ gravityX WRITE setGravityX)
    Q_PROPERTY(double gravityY READ gravityY WRITE setGravityY)
public:
    explicit PhysicsApi(GameRuntime* rt) : m_rt(rt) {}
    double gravityX() const;
    double gravityY() const;
    void setGravityX(double v);
    void setGravityY(double v);
    // 回傳 { gameObject, x, y, normalX, normalY, distance } 或 null
    Q_INVOKABLE QJSValue raycast(double x, double y, double dirX, double dirY, double maxDistance = 100000,
                                 const QJSValue& ignore = QJSValue(), bool includeTriggers = false,
                                 int layerMask = -1);
    Q_INVOKABLE QJSValue overlapPoint(double x, double y, int layerMask = -1);
    Q_INVOKABLE QJSValue overlapCircle(double x, double y, double radius, int layerMask = -1);
    Q_INVOKABLE int layer(const QString& name) const;           // 圖層名稱 → 編號
    Q_INVOKABLE int mask(const QJSValue& layers) const;         // ["Ground", "Enemy"] → 位元遮罩

private:
    GameRuntime* m_rt;
};

class AudioApi : public QObject {
    Q_OBJECT
public:
    explicit AudioApi(GameRuntime* rt) : m_rt(rt) {}
    Q_INVOKABLE int play(const QString& clip, double volume = 1.0);
    Q_INVOKABLE int playMusic(const QString& clip, double volume = 0.6);   // 循環播放，換曲會停掉上一首
    Q_INVOKABLE void stopMusic();
    Q_INVOKABLE void stop(int handle);
    Q_INVOKABLE void stopAll();
    Q_INVOKABLE void setVolume(int handle, double volume);

private:
    GameRuntime* m_rt;
    int m_music = -1;
};

// 永久儲存（像 Unity 的 PlayerPrefs）：最高分、設定…關掉遊戲也不會消失
class StorageApi : public QObject {
    Q_OBJECT
public:
    explicit StorageApi(GameRuntime* rt) : m_rt(rt) {}
    Q_INVOKABLE void setItem(const QString& key, const QJSValue& value);
    Q_INVOKABLE QJSValue getItem(const QString& key, const QJSValue& defaultValue = QJSValue());
    Q_INVOKABLE bool hasItem(const QString& key);
    Q_INVOKABLE void removeItem(const QString& key);
    Q_INVOKABLE void clear();

private:
    QString group() const;
    GameRuntime* m_rt;
};

class ScreenApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(double width READ width)
    Q_PROPERTY(double height READ height)
public:
    explicit ScreenApi(GameRuntime* rt) : m_rt(rt) {}
    double width() const;
    double height() const;
    Q_INVOKABLE void shake(double amount = 8, double duration = 0.3);
    Q_INVOKABLE QJSValue screenToWorld(double x, double y);

private:
    GameRuntime* m_rt;
};

// 除錯繪圖：Draw.line / rect / circle / text（世界座標，只顯示一幀，每幀都要重畫）
class DrawApi : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled)
public:
    explicit DrawApi(GameRuntime* rt) : m_rt(rt) {}
    bool enabled() const { return m_enabled; }
    void setEnabled(bool e) { m_enabled = e; }
    Q_INVOKABLE void line(double x1, double y1, double x2, double y2, const QString& color = "#ff5050", double width = 2);
    Q_INVOKABLE void rect(double x, double y, double w, double h, const QString& color = "#ff5050", double width = 2);
    Q_INVOKABLE void circle(double x, double y, double r, const QString& color = "#ff5050", double width = 2);
    Q_INVOKABLE void text(double x, double y, const QString& text, const QString& color = "#ffffff");

private:
    GameRuntime* m_rt;
    bool m_enabled = true;
};
