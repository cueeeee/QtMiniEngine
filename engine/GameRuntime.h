#pragma once
// GameRuntime —— 遊戲主迴圈：腳本 start/update/lateUpdate → 物理 → 碰撞事件 → 刪除/切場景
// 編輯器的 Play 模式與打包後的 Player 都用它，所以「編輯器裡跑的」=「打包後跑的」。
#include "Physics.h"
#include "Renderer.h"
#include <QElapsedTimer>
#include <QHash>
#include <QJSEngine>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QSizeF>
#include <QTimer>
#include <memory>
#include <vector>

class Project;
class Scene;
class GameObject;
class Component;
class ScriptComponent;
class GameObjectProxy;
class ComponentProxy;
class AudioSystem;

// 每一幀各階段花費的時間（Profiler 用）
struct FrameStats {
    double updateMs = 0, physicsMs = 0, lateMs = 0, otherMs = 0, renderMs = 0;
    int objects = 0, scripts = 0;
    double totalMs() const { return updateMs + physicsMs + lateMs + otherMs + renderMs; }
};

class GameRuntime : public QObject {
    Q_OBJECT
public:
    explicit GameRuntime(Project* project, QObject* parent = nullptr);
    ~GameRuntime() override;

    bool startScene(const QString& sceneName);
    bool startWithJson(const QJsonObject& sceneJson);
    void setSceneOverride(const QString& name, const QJsonObject& json);   // 編輯器：用未存檔的場景
    void setPaused(bool p);
    bool paused() const { return m_paused; }
    void stepFrame();                 // 暫停時前進一幀
    void tick(double dt);             // 手動推進（測試用）

    Scene* scene() const { return m_scene.get(); }
    Project* project() const { return m_project; }
    QJSEngine* engine() const { return m_engine.get(); }
    QSizeF gameSize() const;

    double time = 0;
    double deltaTime = 0;
    double unscaledDeltaTime = 0;
    double timeScale = 1.0;          // 0 = 暫停遊戲時間、0.5 = 慢動作
    int frameCount = 0;

    Physics& physics() { return m_physics; }
    QList<DebugShape>& debugShapes() { return m_debug; }
    const QList<FrameStats>& stats() const { return m_stats; }
    void recordRenderTime(double ms);
    int reloadScript(const QString& relPath);   // Play 中修改腳本：保留狀態、換上新的函式
    QJSValue scriptInstances(GameObject* go);
    AudioSystem* audio() const { return m_audio; }
    CameraView cameraView() const;   // 主攝影機 + 震動
    void shake(double amount, double duration);

    // 給 ScriptApi 用
    QJSValue goValue(GameObject* go);
    QJSValue componentValue(Component* c);
    QJSValue scriptInstance(GameObject* go, const QString& fileName);
    GameObject* fromValue(const QJSValue& v) const;
    void requestDestroy(GameObject* go);
    void requestLoad(const QString& sceneName);
    GameObject* instantiate(GameObject* source, const QPointF& pos);
    GameObject* instantiatePrefab(const QString& relPath, const QPointF& pos);
    void callMethod(GameObject* go, const QString& method, const QJSValueList& args = {});
    GameObject* createObject(const QString& name, const QPointF& pos);
    void addedComponent(GameObject* go, Component* c);
    void requestQuit();

signals:
    void frameFinished();
    void quitRequested();

private:
    struct Instance {
        GameObject* go = nullptr;
        ScriptComponent* comp = nullptr;
        QJSValue obj;
        bool started = false;
        bool failed = false;
    };

    void onTimer();
    bool loadJson(const QJsonObject& sceneJson);
    void clearRuntimeState();
    void setupScripts(GameObject* go);
    void createInstance(GameObject* go, ScriptComponent* sc);
    void bindComponents(Instance& inst);
    bool call(Instance& inst, const QString& method, const QJSValueList& args = {});
    void dispatch(GameObject* go, const QString& method, GameObject* other);
    void invalidate(GameObject* go);
    void processDestroyQueue();
    void reportError(Instance& inst, const QJSValue& err, const QString& where);
    void processUI();
    void updateComponents(double dt);

    std::unique_ptr<QJSEngine> m_engine;    // 必須最早建立、最後釋放
    Project* m_project;
    std::unique_ptr<Scene> m_scene;
    Physics m_physics;
    QTimer m_timer;
    QElapsedTimer m_clock;
    bool m_paused = false;
    bool m_quit = false;

    std::vector<std::unique_ptr<Instance>> m_instances;
    QHash<GameObject*, GameObjectProxy*> m_goProxies;
    QHash<GameObject*, QJSValue> m_goValues;
    QHash<Component*, ComponentProxy*> m_compProxies;
    QHash<Component*, QJSValue> m_compValues;
    QList<GameObject*> m_destroyQueue;
    QString m_pendingLoad;
    QHash<QString, QJsonObject> m_overrides;
    QJSValue m_makeComponent;
    QJSValue m_makeGameObject;
    AudioSystem* m_audio = nullptr;
    QList<DebugShape> m_debug;
    QList<FrameStats> m_stats;
    QJSValue m_jsTick;
    QJSValue m_jsReset;
    double m_shakeAmount = 0;
    double m_shakeTime = 0;
    double m_shakeDuration = 0;
    QPointF m_shakeOffset;
};
