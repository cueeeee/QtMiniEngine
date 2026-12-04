#include "GameRuntime.h"
#include "Assets.h"
#include "Audio.h"
#include "Prefab.h"
#include "Input.h"
#include "Log.h"
#include "Project.h"
#include "Scene.h"
#include "ScriptApi.h"
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSettings>
#include <QJSValueIterator>
#include <algorithm>
#include <climits>
#include <cmath>

// =====================================================================
//  GameRuntime
// =====================================================================
GameRuntime::GameRuntime(Project* project, QObject* parent)
    : QObject(parent), m_engine(std::make_unique<QJSEngine>()), m_project(project),
      m_scene(std::make_unique<Scene>())
{
    QJSValue global = m_engine->globalObject();
    auto expose = [&](const char* name, QObject* obj) {
        QJSEngine::setObjectOwnership(obj, QJSEngine::CppOwnership);
        global.setProperty(name, m_engine->newQObject(obj));
    };
    auto* input = new InputApi(this);
    auto* debug = new DebugApi(this);
    auto* timeApi = new TimeApi(this);
    auto* sceneApi = new SceneApi(this);
    auto* gameApi = new GameApi(this);
    auto* physicsApi = new PhysicsApi(this);
    auto* audioApi = new AudioApi(this);
    auto* storageApi = new StorageApi(this);
    auto* screenApi = new ScreenApi(this);
    auto* drawApi = new DrawApi(this);
    drawApi->setParent(this);
    for (QObject* o : {static_cast<QObject*>(input), static_cast<QObject*>(debug), static_cast<QObject*>(timeApi),
                       static_cast<QObject*>(sceneApi), static_cast<QObject*>(gameApi), static_cast<QObject*>(physicsApi),
                       static_cast<QObject*>(audioApi), static_cast<QObject*>(storageApi), static_cast<QObject*>(screenApi)})
        o->setParent(this);
    m_audio = new AudioSystem(this);
    m_physics.gravity = QPointF(project->gravityX, project->gravityY);
    expose("Input", input);
    expose("Debug", debug);
    expose("Time", timeApi);
    expose("__SceneNative", sceneApi);
    expose("Game", gameApi);
    expose("Physics", physicsApi);
    expose("Audio", audioApi);
    expose("Storage", storageApi);
    expose("Screen", screenApi);
    expose("Draw", drawApi);

    m_engine->evaluate(R"JS(
var GameData = {};   // 跨場景保存資料用（例如分數）
var console = {
  log:   function() { Debug.log(Array.prototype.slice.call(arguments).join(' ')); },
  warn:  function() { Debug.warn(Array.prototype.slice.call(arguments).join(' ')); },
  error: function() { Debug.error(Array.prototype.slice.call(arguments).join(' ')); }
};
var Mathf = {
  clamp: function(v, a, b) { return Math.min(Math.max(v, a), b); },
  lerp: function(a, b, t) { return a + (b - a) * Math.min(Math.max(t, 0), 1); },
  moveTowards: function(cur, target, maxDelta) {
    if (Math.abs(target - cur) <= maxDelta) return target;
    return cur + Math.sign(target - cur) * maxDelta;
  },
  distance: function(x1, y1, x2, y2) { return Math.sqrt((x2-x1)*(x2-x1) + (y2-y1)*(y2-y1)); }
};
)JS");

    // 把 ComponentProxy 包成「有屬性的 JS 物件」：this.transform.x = 10 → native.set("x", 10)
    m_makeComponent = m_engine->evaluate(R"JS(
(function(native, names) {
  var o = { native: native, type: native.type() };
  Object.defineProperty(o, "toString", { value: function() { return "Component(" + native.type() + ")"; } });
  names.forEach(function(n) {
    Object.defineProperty(o, n, {
      get: function() { return native.get(n); },
      set: function(v) { native.set(n, v); },
      enumerable: true
    });
  });
  return o;
})
)JS");

    // Scene 全域物件（JS 包一層，因為 QObject 已占用 destroy 這個名字）
    global.setProperty("Scene", m_engine->evaluate(R"JS(
(function(S) {
  return {
    get name() { return S.name; },
    find: function(n) { return S.find(n); },
    findWithTag: function(t) { return S.findWithTag(t); },
    findAllWithTag: function(t) { return S.findAllWithTag(t); },
    instantiate: function(src, x, y) { return S.instantiate(src, x || 0, y || 0); },
    create: function(n, x, y) { return S.create(n || "GameObject", x || 0, y || 0); },
    destroy: function(o) { S.destroyObject(o); },
    load: function(n) { S.load(n); },
    reload: function() { S.reload(); }
  };
})(__SceneNative)
)JS"));

    // GameObject 的 JS 包裝：other.name / other.x / other.destroy() / other.getComponent("...")
    m_makeGameObject = m_engine->evaluate(R"JS(
(function() {
  var proto = {
    get name() { return this.native.name; },     set name(v) { this.native.name = v; },
    get tag() { return this.native.tag; },       set tag(v) { this.native.tag = v; },
    get active() { return this.native.active; }, set active(v) { this.native.active = v; },
    get x() { return this.native.x; },           set x(v) { this.native.x = v; },
    get y() { return this.native.y; },           set y(v) { this.native.y = v; },
    get alive() { return this.native.alive; },
    get transform() { return this.native.getComponent("Transform"); },
    get layer() { return this.native.layer; },
    set layer(v) { this.native.layer = (typeof v === "string") ? Physics.layer(v) : v; },
    // 呼叫這個物件所有腳本上的同名方法：other.sendMessage("takeDamage", 10)
    sendMessage: function(method) {
      var args = Array.prototype.slice.call(arguments, 1);
      var scripts = this.native.getScripts();
      for (var i = 0; i < scripts.length; i++)
        if (typeof scripts[i][method] === "function") scripts[i][method].apply(scripts[i], args);
    },
    destroy: function() { this.native.destroyObject(); },
    getComponent: function(t) { return this.native.getComponent(t); },
    addComponent: function(t) { return this.native.addComponent(t); },
    getScript: function(n) { return this.native.getScript(n || ""); },
    getParent: function() { return this.native.getParent(); },
    getScripts: function() { return this.native.getScripts(); },
    toString: function() { return "GameObject(" + this.native.name + ")"; }
  };
  return function(native) { var o = Object.create(proto); o.native = native; return o; };
})()
)JS");

    // Tween（補間動畫）、Timer（計時器）、Events（事件）——用 JavaScript 實作，每幀由 C++ 呼叫 tick
    QJSValue lib = m_engine->evaluate(R"JS(
(function() {
  var tweens = [], timers = [], listeners = {}, nextId = 1;
  function report(where, e) {
    Debug.error(where + ": " + e + (e && e.lineNumber ? " (line " + e.lineNumber + ")" : ""));
  }
  function parseColor(s) {
    var h = String(s).replace("#", "");
    if (h.length === 6) h = "ff" + h;
    var n = parseInt(h, 16);
    return { a: (n >>> 24) & 255, r: (n >>> 16) & 255, g: (n >>> 8) & 255, b: n & 255 };
  }
  function hex(c) {
    function p(v) { v = Math.max(0, Math.min(255, Math.round(v))); return (v < 16 ? "0" : "") + v.toString(16); }
    return "#" + p(c.a) + p(c.r) + p(c.g) + p(c.b);
  }
  var Ease = {
    linear: function(t) { return t; },
    easeInQuad: function(t) { return t * t; },
    easeOutQuad: function(t) { return t * (2 - t); },
    easeInOutQuad: function(t) { return t < 0.5 ? 2 * t * t : -1 + (4 - 2 * t) * t; },
    easeInCubic: function(t) { return t * t * t; },
    easeOutCubic: function(t) { var u = t - 1; return u * u * u + 1; },
    easeInOutCubic: function(t) { return t < 0.5 ? 4 * t * t * t : (t - 1) * (2 * t - 2) * (2 * t - 2) + 1; },
    easeInBack: function(t) { var c = 1.70158; return (c + 1) * t * t * t - c * t * t; },
    easeOutBack: function(t) { var c = 1.70158, u = t - 1; return 1 + (c + 1) * u * u * u + c * u * u; },
    easeOutElastic: function(t) {
      if (t === 0 || t === 1) return t;
      return Math.pow(2, -10 * t) * Math.sin((t * 10 - 0.75) * (2 * Math.PI) / 3) + 1;
    },
    easeOutBounce: function(t) {
      var n = 7.5625, d = 2.75;
      if (t < 1 / d) return n * t * t;
      if (t < 2 / d) { t -= 1.5 / d; return n * t * t + 0.75; }
      if (t < 2.5 / d) { t -= 2.25 / d; return n * t * t + 0.9375; }
      t -= 2.625 / d; return n * t * t + 0.984375;
    }
  };
  function alive(t) {
    if (!t) return false;
    if (typeof t.alive === "boolean") return t.alive;
    if (t.native && typeof t.native.type === "function") return t.native.type() !== "";
    return true;
  }
  function lerp(a, b, k) {
    if (typeof a === "number") return a + (b - a) * k;
    if (typeof a === "string" && a.charAt(0) === "#") {
      var x = parseColor(a), y = parseColor(b);
      return hex({ a: x.a + (y.a - x.a) * k, r: x.r + (y.r - x.r) * k, g: x.g + (y.g - x.g) * k, b: x.b + (y.b - x.b) * k });
    }
    if (a && typeof a === "object") return { x: a.x + (b.x - a.x) * k, y: a.y + (b.y - a.y) * k };
    return k < 1 ? a : b;
  }
  function Handle(tw) { this._tw = tw; }
  Handle.prototype.then = function(fn) { this._tw.done.push(fn); return this; };
  Handle.prototype.stop = function() { this._tw.dead = true; };
  var Tween = {
    Ease: Ease,
    // Tween.to(this.transform, { x: 100, rotation: 90 }, 0.5, "easeOutBack", { delay, loop, yoyo, unscaled })
    to: function(target, props, duration, easing, opts) {
      opts = opts || {};
      var tw = { target: target, props: props, duration: Math.max(0.0001, duration || 0.3),
                 ease: typeof easing === "function" ? easing : (Ease[easing] || Ease.easeOutQuad),
                 delay: opts.delay || 0, loop: opts.loop || 0, yoyo: !!opts.yoyo, unscaled: !!opts.unscaled,
                 t: 0, from: null, done: [], dead: false, forward: true };
      if (opts.onComplete) tw.done.push(opts.onComplete);
      tweens.push(tw);
      return new Handle(tw);
    },
    stopAll: function(target) {
      tweens.forEach(function(t) { if (!target || t.target === target) t.dead = true; });
    },
    get count() { return tweens.length; }
  };
  function updateTweens(dt, udt) {
    var list = tweens.slice();
    for (var i = 0; i < list.length; i++) {
      var tw = list[i];
      if (tw.dead) continue;
      if (!alive(tw.target)) { tw.dead = true; continue; }
      var d = tw.unscaled ? udt : dt;
      if (tw.delay > 0) { tw.delay -= d; continue; }
      if (!tw.from) {
        tw.from = {};
        for (var k in tw.props) {
          var v = tw.target[k];
          tw.from[k] = (v && typeof v === "object") ? { x: v.x, y: v.y } : v;
        }
      }
      tw.t += d;
      var p = Math.min(1, tw.t / tw.duration);
      var e = tw.ease(tw.forward ? p : 1 - p);
      for (var key in tw.props) tw.target[key] = lerp(tw.from[key], tw.props[key], e);
      if (p >= 1) {
        if (tw.loop !== 0) {
          if (tw.loop > 0) tw.loop--;
          tw.t = 0;
          if (tw.yoyo) tw.forward = !tw.forward;
        } else {
          tw.dead = true;
          for (var j = 0; j < tw.done.length; j++) {
            try { tw.done[j](); } catch (err) { report("Tween callback", err); }
          }
        }
      }
    }
    tweens = tweens.filter(function(t) { return !t.dead; });
  }
  var Timer = {
    after: function(seconds, fn, opts) {
      var id = nextId++;
      timers.push({ id: id, t: seconds, fn: fn, repeat: 0, unscaled: !!(opts && opts.unscaled) });
      return id;
    },
    every: function(seconds, fn, opts) {
      var id = nextId++;
      timers.push({ id: id, t: seconds, fn: fn, repeat: Math.max(0.001, seconds), unscaled: !!(opts && opts.unscaled) });
      return id;
    },
    cancel: function(id) { timers.forEach(function(t) { if (t.id === id) t.dead = true; }); },
    cancelAll: function() { timers = []; }
  };
  function updateTimers(dt, udt) {
    var list = timers.slice();
    for (var i = 0; i < list.length; i++) {
      var tm = list[i];
      if (tm.dead) continue;
      tm.t -= tm.unscaled ? udt : dt;
      if (tm.t <= 0) {
        try { tm.fn(); } catch (err) { report("Timer callback", err); }
        if (tm.repeat > 0) tm.t += tm.repeat; else tm.dead = true;
      }
    }
    timers = timers.filter(function(t) { return !t.dead; });
  }
  var Events = {
    on: function(name, fn) { (listeners[name] = listeners[name] || []).push(fn); return fn; },
    once: function(name, fn) {
      var wrap = function() { Events.off(name, wrap); fn.apply(null, arguments); };
      return Events.on(name, wrap);
    },
    off: function(name, fn) {
      var l = listeners[name];
      if (!l) return;
      if (!fn) { delete listeners[name]; return; }
      var i = l.indexOf(fn);
      if (i >= 0) l.splice(i, 1);
    },
    emit: function(name) {
      var args = Array.prototype.slice.call(arguments, 1);
      var l = (listeners[name] || []).slice();
      for (var i = 0; i < l.length; i++) {
        try { l[i].apply(null, args); } catch (err) { report("Event \"" + name + "\"", err); }
      }
    }
  };
  return {
    Tween: Tween, Timer: Timer, Events: Events,
    tick: function(dt, udt) { updateTimers(dt, udt); updateTweens(dt, udt); },
    reset: function() { tweens = []; timers = []; listeners = {}; }
  };
})()
)JS");
    if (lib.isError())
        Log::error("內建腳本函式庫載入失敗：" + lib.toString());
    global.setProperty("Tween", lib.property("Tween"));
    global.setProperty("Timer", lib.property("Timer"));
    global.setProperty("Events", lib.property("Events"));
    m_jsTick = lib.property("tick");
    m_jsReset = lib.property("reset");

    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &GameRuntime::onTimer);
}

GameRuntime::~GameRuntime()
{
    m_timer.stop();
    m_audio->stopAll();
    m_instances.clear();
    m_goValues.clear();
    m_compValues.clear();
    m_makeComponent = QJSValue();
    m_makeGameObject = QJSValue();
    m_jsTick = QJSValue();
    m_jsReset = QJSValue();
    m_scene.reset();
    m_engine.reset();
}

QSizeF GameRuntime::gameSize() const
{
    return QSizeF(m_project->width, m_project->height);
}

void GameRuntime::setSceneOverride(const QString& name, const QJsonObject& json)
{
    m_overrides[name] = json;
}

bool GameRuntime::startScene(const QString& sceneName)
{
    QJsonObject json;
    if (m_overrides.contains(sceneName)) {
        json = m_overrides.value(sceneName);
    } else {
        Scene tmp;
        if (!tmp.load(m_project->scenePath(sceneName)))
            return false;
        json = tmp.toJson();
    }
    return startWithJson(json);
}

bool GameRuntime::startWithJson(const QJsonObject& sceneJson)
{
    Input::reset();
    Assets::clearCache();
    if (!loadJson(sceneJson))
        return false;
    m_clock.start();
    m_timer.start(16);
    return true;
}

void GameRuntime::setPaused(bool p)
{
    m_paused = p;
    m_clock.restart();
}

void GameRuntime::stepFrame()
{
    tick(1.0 / 60.0);
}

bool GameRuntime::loadJson(const QJsonObject& sceneJson)
{
    if (m_jsReset.isCallable())
        m_jsReset.call();   // 切換場景：清掉舊場景的 Tween / Timer / 事件監聽
    clearRuntimeState();
    m_scene->fromJson(sceneJson);
    m_physics.reset();
    for (GameObject* root : QList<GameObject*>(m_scene->roots()))
        setupScripts(root);
    Log::info("載入場景：" + m_scene->name);
    return true;
}

void GameRuntime::clearRuntimeState()
{
    for (GameObject* root : QList<GameObject*>(m_scene->roots()))
        invalidate(root);
    m_instances.clear();
    m_goValues.clear();
    m_compValues.clear();
    m_goProxies.clear();
    m_compProxies.clear();
    m_destroyQueue.clear();
}

void GameRuntime::setupScripts(GameObject* go)
{
    for (const auto& c : go->components)
        if (auto* sc = dynamic_cast<ScriptComponent*>(c.get()))
            createInstance(go, sc);
    for (GameObject* child : QList<GameObject*>(go->children))
        setupScripts(child);
}

void GameRuntime::createInstance(GameObject* go, ScriptComponent* sc)
{
    auto inst = std::make_unique<Instance>();
    inst->go = go;
    inst->comp = sc;
    if (sc->script.isEmpty()) {
        inst->failed = true;
    } else {
        QString abs = m_project->assetAbs(sc->script);
        QFile f(abs);
        if (!f.open(QIODevice::ReadOnly)) {
            Log::error(QString("找不到腳本 %1（物件 %2）").arg(sc->script, go->name));
            inst->failed = true;
        } else {
            QJSValue v = m_engine->evaluate(ScriptComponent::wrapSource(QString::fromUtf8(f.readAll())), abs, 0);
            if (v.isError()) {
                reportError(*inst, v, "載入");
            } else if (!v.isObject()) {
                Log::error(QString("%1：腳本內容必須是一個物件 { ... }").arg(sc->script));
                inst->failed = true;
            } else {
                inst->obj = v;
                for (auto it = sc->fields.constBegin(); it != sc->fields.constEnd(); ++it)
                    v.setProperty(it.key(), m_engine->toScriptValue(it.value()));
                bindComponents(*inst);
            }
        }
    }
    m_instances.push_back(std::move(inst));
}

void GameRuntime::bindComponents(Instance& inst)
{
    if (!inst.obj.isObject() || !inst.go)
        return;
    auto bind = [&](const QString& key, const QJSValue& value) {
        if (!inst.obj.hasOwnProperty(key) || key == "gameObject" || key == "transform")
            inst.obj.setProperty(key, value);
    };
    bind("gameObject", goValue(inst.go));
    bind("transform", componentValue(inst.go->transform()));
    static const QList<QPair<QString, QString>> shortcuts = {
        {"SpriteRenderer", "sprite"}, {"TextRenderer", "text"}, {"Rigidbody2D", "rigidbody"},
        {"BoxCollider2D", "collider"}, {"Camera", "camera"}};
    for (const auto& s : shortcuts)
        if (Component* c = inst.go->getComponent(s.first))
            bind(s.second, componentValue(c));
}

void GameRuntime::addedComponent(GameObject* go, Component* c)
{
    if (auto* sc = dynamic_cast<ScriptComponent*>(c))
        createInstance(go, sc);
    for (auto& inst : m_instances)
        if (inst->go == go)
            bindComponents(*inst);
}

void GameRuntime::reportError(Instance& inst, const QJSValue& err, const QString& where)
{
    inst.failed = true;
    QString file = inst.comp ? inst.comp->script : QString("?");
    int line = err.property("lineNumber").toInt();
    Log::error(QString("%1:%2  %3  （%4，物件 %5）— 這個腳本已停用")
                   .arg(file).arg(line).arg(err.toString(), where, inst.go ? inst.go->name : QString("?")));
}

bool GameRuntime::call(Instance& inst, const QString& method, const QJSValueList& args)
{
    if (inst.failed || !inst.obj.isObject())
        return false;
    QJSValue fn = inst.obj.property(method);
    if (!fn.isCallable())
        return false;
    QJSValue r = fn.callWithInstance(inst.obj, args);
    if (r.isError()) {
        reportError(inst, r, method + "()");
        return false;
    }
    return true;
}

void GameRuntime::dispatch(GameObject* go, const QString& method, GameObject* other)
{
    if (!go || !other)
        return;
    for (size_t i = 0; i < m_instances.size(); ++i) {
        Instance* in = m_instances[i].get();
        if (in->go == go && in->comp->enabled && go->activeInHierarchy())
            call(*in, method, {goValue(other)});
    }
}

void GameRuntime::onTimer()
{
    double dt = m_clock.restart() / 1000.0;
    if (m_paused)
        return;
    tick(std::clamp(dt, 0.0001, 0.05));
}

void GameRuntime::tick(double dt)
{
    unscaledDeltaTime = dt;
    dt *= std::max(0.0, timeScale);
    deltaTime = dt;
    time += dt;
    ++frameCount;

    // 攝影機震動
    if (m_shakeTime < m_shakeDuration) {
        m_shakeTime += unscaledDeltaTime;
        double k = m_shakeAmount * std::max(0.0, 1.0 - m_shakeTime / m_shakeDuration);
        auto* rng = QRandomGenerator::global();
        m_shakeOffset = QPointF((rng->generateDouble() * 2 - 1) * k, (rng->generateDouble() * 2 - 1) * k);
    } else {
        m_shakeOffset = QPointF();
    }

    QElapsedTimer phase;
    phase.start();
    FrameStats st;
    m_debug.clear();   // Draw API 的圖形每幀重畫
    processUI();

    auto runPhase = [&](const QString& method) {
        for (size_t i = 0; i < m_instances.size(); ++i) {
            Instance* in = m_instances[i].get();      // 迴圈中可能新增物件 → 用 index + 指標
            if (!in->go || in->failed || !in->comp->enabled || !in->go->activeInHierarchy())
                continue;
            if (!in->started) {
                in->started = true;
                call(*in, "start");
                if (in->failed)
                    continue;
            }
            call(*in, method, {dt});
        }
    };

    runPhase("update");
    if (m_jsTick.isCallable()) {
        QJSValue r = m_jsTick.call({dt, unscaledDeltaTime});
        if (r.isError())
            Log::error("Tween / Timer：" + r.toString());
    }
    st.updateMs = phase.nsecsElapsed() / 1e6;
    phase.restart();

    // 物理（拆成小步，避免高速穿透）
    int steps = dt <= 0 ? 0 : std::max(1, int(std::ceil(dt / (1.0 / 120.0))));
    double h = steps ? dt / steps : 0;
    for (int s = 0; s < steps; ++s) {
        QList<ContactEvent> events;
        m_physics.step(m_scene.get(), h, events);
        for (const ContactEvent& e : events) {
            GameObject* a = m_scene->findById(e.a);
            GameObject* b = m_scene->findById(e.b);
            static const char* names[] = {"onCollisionEnter", "onCollisionExit", "onTriggerEnter", "onTriggerExit"};
            dispatch(a, names[e.kind], b);
            dispatch(b, names[e.kind], a);
        }
    }

    st.physicsMs = phase.nsecsElapsed() / 1e6;
    phase.restart();
    runPhase("lateUpdate");
    st.lateMs = phase.nsecsElapsed() / 1e6;
    phase.restart();
    updateComponents(dt);

    processDestroyQueue();
    m_instances.erase(std::remove_if(m_instances.begin(), m_instances.end(),
                                     [](const std::unique_ptr<Instance>& in) { return in->go == nullptr; }),
                      m_instances.end());
    Input::endFrame();
    st.otherMs = phase.nsecsElapsed() / 1e6;
    st.objects = int(m_scene->allInOrder().size());
    st.scripts = int(m_instances.size());
    m_stats.append(st);
    while (m_stats.size() > 300)
        m_stats.removeFirst();

    if (!m_pendingLoad.isEmpty()) {
        QString name = m_pendingLoad;
        m_pendingLoad.clear();
        QJsonObject json;
        bool ok = true;
        if (m_overrides.contains(name)) {
            json = m_overrides.value(name);
        } else {
            Scene tmp;
            ok = tmp.load(m_project->scenePath(name));
            json = tmp.toJson();
        }
        if (ok)
            loadJson(json);
        else
            Log::error("Scene.load：找不到場景 " + name);
    }

    emit frameFinished();
    if (m_quit) {
        m_quit = false;
        emit quitRequested();
    }
}

void GameRuntime::requestDestroy(GameObject* go)
{
    if (go && !m_destroyQueue.contains(go))
        m_destroyQueue.append(go);
}

void GameRuntime::processDestroyQueue()
{
    while (!m_destroyQueue.isEmpty()) {
        GameObject* go = m_destroyQueue.takeFirst();
        // 確認物件仍存在（可能已隨父物件一起刪除）
        bool exists = false;
        for (GameObject* g : m_scene->allInOrder())
            if (g == go) {
                exists = true;
                break;
            }
        if (!exists)
            continue;
        invalidate(go);
        m_scene->destroyObject(go);
    }
}

void GameRuntime::invalidate(GameObject* go)
{
    for (GameObject* c : go->children)
        invalidate(c);
    for (auto& in : m_instances)
        if (in->go == go)
            in->go = nullptr;
    if (auto* p = m_goProxies.take(go))
        p->go = nullptr;
    m_goValues.remove(go);
    for (const auto& c : go->components) {
        if (auto* cp = m_compProxies.take(c.get()))
            cp->comp = nullptr;
        m_compValues.remove(c.get());
        if (auto* as = dynamic_cast<AudioSource*>(c.get()); as && as->handle >= 0 && as->loop)
            m_audio->stop(as->handle);
    }
}

// ------------------------------------------------------------------ UI 按鈕
void GameRuntime::processUI()
{
    UIButton* top = nullptr;
    int topOrder = INT_MIN;
    QList<UIButton*> buttons;
    for (GameObject* go : m_scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        auto* b = go->get<UIButton>();
        if (!b || !b->enabled)
            continue;
        buttons << b;
        if (Renderer::uiBounds(go).contains(Input::mouseScreen) && b->sortingOrder >= topOrder) {
            top = b;
            topOrder = b->sortingOrder;
        }
    }
    QList<UIButton*> clicked;
    for (UIButton* b : buttons) {
        b->hovered = (b == top);
        if (b == top && b->interactable && Input::mouseDown(0))
            b->pressed = true;
        if (Input::mouseUp(0) && b->pressed) {
            b->pressed = false;
            if (b == top && b->interactable)
                clicked << b;
        }
        if (!Input::mouse(0) && !Input::mouseUp(0))
            b->pressed = false;
    }
    for (UIButton* b : clicked) {
        QString m = b->method.trimmed();
        if (m.startsWith("load:")) {
            requestLoad(m.mid(5).trimmed());
        } else if (m == "quit") {
            requestQuit();
        } else {
            GameObject* target = b->target.trimmed().isEmpty() ? b->gameObject : m_scene->find(b->target.trimmed());
            if (!target) {
                Log::warn(QString("按鈕 %1：找不到目標物件 %2").arg(b->gameObject->name, b->target));
                continue;
            }
            callMethod(target, m.isEmpty() ? QString("onClick") : m, {goValue(b->gameObject)});
        }
    }
}

void GameRuntime::callMethod(GameObject* go, const QString& method, const QJSValueList& args)
{
    bool handled = false;
    for (size_t i = 0; i < m_instances.size(); ++i) {
        Instance* in = m_instances[i].get();
        if (in->go != go || in->failed || !in->obj.isObject())
            continue;
        if (!in->obj.property(method).isCallable())
            continue;
        if (!in->started) {
            in->started = true;
            call(*in, "start");
        }
        call(*in, method, args);
        handled = true;
    }
    if (!handled)
        Log::warn(QString("%1 身上沒有腳本提供 %2()").arg(go->name, method));
}

// ------------------------------------------------------------------ 動畫 / 粒子 / 音效
void GameRuntime::updateComponents(double dt)
{
    for (GameObject* go : m_scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        for (const auto& c : go->components) {
            if (!c->enabled)
                continue;
            if (auto* an = dynamic_cast<SpriteAnimator*>(c.get())) {
                an->advance(dt);
            } else if (auto* ps = dynamic_cast<ParticleSystem*>(c.get())) {
                ps->simulate(dt, go->worldPosition(), m_physics.gravity);
            } else if (auto* as = dynamic_cast<AudioSource*>(c.get())) {
                if (!as->started) {
                    as->started = true;
                    if (as->playOnStart)
                        as->requestPlay = true;
                }
                if (as->requestStop) {
                    as->requestStop = false;
                    m_audio->stop(as->handle);
                    as->handle = -1;
                }
                if (as->requestPlay) {
                    as->requestPlay = false;
                    if (as->loop && as->handle >= 0)
                        m_audio->stop(as->handle);
                    if (!as->clip.isEmpty())
                        as->handle = m_audio->play(m_project->assetAbs(as->clip), as->volume, as->loop);
                }
            }
        }
    }
}

CameraView GameRuntime::cameraView() const
{
    CameraView v = Renderer::mainCamera(m_scene.get());
    v.center += m_shakeOffset;
    return v;
}

void GameRuntime::shake(double amount, double duration)
{
    m_shakeAmount = amount;
    m_shakeDuration = std::max(0.01, duration);
    m_shakeTime = 0;
}

GameObject* GameRuntime::instantiatePrefab(const QString& relPath, const QPointF& pos)
{
    GameObject* go = Prefab::instantiate(m_scene.get(), relPath);
    if (!go)
        return nullptr;
    go->active = true;
    go->setWorldPosition(pos);
    setupScripts(go);
    return go;
}

void GameRuntime::requestLoad(const QString& sceneName) { m_pendingLoad = sceneName; }
void GameRuntime::requestQuit() { m_quit = true; }

QJSValue GameRuntime::goValue(GameObject* go)
{
    if (!go)
        return QJSValue(QJSValue::NullValue);
    auto it = m_goValues.find(go);
    if (it != m_goValues.end())
        return *it;
    auto* proxy = new GameObjectProxy(this, go);
    QJSEngine::setObjectOwnership(proxy, QJSEngine::CppOwnership);
    m_goProxies.insert(go, proxy);
    QJSValue v = m_makeGameObject.call({m_engine->newQObject(proxy)});
    m_goValues.insert(go, v);
    return v;
}

QJSValue GameRuntime::componentValue(Component* c)
{
    if (!c)
        return QJSValue(QJSValue::NullValue);
    auto it = m_compValues.find(c);
    if (it != m_compValues.end())
        return *it;
    auto* proxy = new ComponentProxy(this, c);
    proxy->setParent(this);
    QJSEngine::setObjectOwnership(proxy, QJSEngine::CppOwnership);
    m_compProxies.insert(c, proxy);
    QStringList names{"enabled"};
    for (const Property& p : c->properties())
        names << p.name;
    QJSValue v = m_makeComponent.call({m_engine->newQObject(proxy), m_engine->toScriptValue(names)});
    m_compValues.insert(c, v);
    return v;
}

QJSValue GameRuntime::scriptInstance(GameObject* go, const QString& fileName)
{
    for (auto& in : m_instances) {
        if (in->go != go || !in->obj.isObject())
            continue;
        if (fileName.isEmpty() || in->comp->script == fileName ||
            QFileInfo(in->comp->script).completeBaseName() == fileName ||
            QFileInfo(in->comp->script).fileName() == fileName)
            return in->obj;
    }
    return QJSValue(QJSValue::NullValue);
}

GameObject* GameRuntime::fromValue(const QJSValue& v) const
{
    QJSValue n = (v.isObject() && v.hasProperty("native")) ? v.property("native") : v;
    if (n.isQObject())
        if (auto* p = qobject_cast<GameObjectProxy*>(n.toQObject()))
            return p->go;
    if (v.isString())
        return m_scene->find(v.toString());
    return nullptr;
}

GameObject* GameRuntime::instantiate(GameObject* source, const QPointF& pos)
{
    if (!source)
        return nullptr;
    GameObject* clone = m_scene->instantiateFromJson(source->toJson(), source->parent, false);
    clone->active = true;
    clone->setWorldPosition(pos);
    setupScripts(clone);
    return clone;
}

GameObject* GameRuntime::createObject(const QString& name, const QPointF& pos)
{
    GameObject* go = m_scene->createObject(name);
    go->transform()->position = pos;
    return go;
}

// =====================================================================
//  Script API
// =====================================================================
GameObjectProxy::GameObjectProxy(GameRuntime* rt, GameObject* g) : go(g), m_rt(rt) { setParent(rt); }
QString GameObjectProxy::name() const { return go ? go->name : QString(); }
void GameObjectProxy::setName(const QString& n) { if (go) go->name = n; }
QString GameObjectProxy::tag() const { return go ? go->tag : QString(); }
void GameObjectProxy::setTag(const QString& t) { if (go) go->tag = t; }
bool GameObjectProxy::active() const { return go && go->active; }
void GameObjectProxy::setActive(bool a) { if (go) go->active = a; }
double GameObjectProxy::x() const { return go ? go->worldPosition().x() : 0; }
double GameObjectProxy::y() const { return go ? go->worldPosition().y() : 0; }
void GameObjectProxy::setX(double v) { if (go) go->setWorldPosition(QPointF(v, go->worldPosition().y())); }
void GameObjectProxy::setY(double v) { if (go) go->setWorldPosition(QPointF(go->worldPosition().x(), v)); }

QJSValue GameObjectProxy::getComponent(const QString& type)
{
    return go ? m_rt->componentValue(go->getComponent(type)) : QJSValue(QJSValue::NullValue);
}

QJSValue GameObjectProxy::addComponent(const QString& type)
{
    if (!go)
        return QJSValue(QJSValue::NullValue);
    Component* c = go->addComponent(type);
    if (!c) {
        Log::warn(QString("addComponent(\"%1\") 失敗（類型不存在或已經有了）").arg(type));
        return QJSValue(QJSValue::NullValue);
    }
    m_rt->addedComponent(go, c);
    return m_rt->componentValue(c);
}

QJSValue GameObjectProxy::getScript(const QString& fileName)
{
    return go ? m_rt->scriptInstance(go, fileName) : QJSValue(QJSValue::NullValue);
}

QJSValue GameObjectProxy::getScripts() { return go ? m_rt->scriptInstances(go) : m_rt->engine()->newArray(0); }
int GameObjectProxy::layer() const { return go ? go->layer : 0; }
void GameObjectProxy::setLayer(int l) { if (go) go->layer = std::clamp(l, 0, 7); }

QJSValue GameObjectProxy::getParent()
{
    return go ? m_rt->goValue(go->parent) : QJSValue(QJSValue::NullValue);
}

void GameObjectProxy::destroyObject() { if (go) m_rt->requestDestroy(go); }

QJSValue ComponentProxy::get(const QString& name)
{
    if (!comp)
        return QJSValue();
    if (name == "enabled")
        return QJSValue(comp->enabled);
    Property p;
    if (!comp->findProperty(name, &p))
        return QJSValue();
    return m_rt->engine()->toScriptValue(Prop::toScriptFriendly(p, p.get()));
}

void ComponentProxy::set(const QString& name, const QJSValue& value)
{
    if (comp)
        comp->setProperty(name, value.toVariant());
}

QString ComponentProxy::type() const { return comp ? comp->typeName() : QString(); }

bool InputApi::getKey(const QString& k) const { return Input::key(k); }
bool InputApi::getKeyDown(const QString& k) const { return Input::keyDown(k); }
bool InputApi::getKeyUp(const QString& k) const { return Input::keyUp(k); }
bool InputApi::getMouseButton(int b) const { return Input::mouse(b); }
bool InputApi::getMouseButtonDown(int b) const { return Input::mouseDown(b); }
double InputApi::mouseX() const { return Input::mouseWorld.x(); }
double InputApi::mouseY() const { return Input::mouseWorld.y(); }
double InputApi::getAxis(const QString& axis) const
{
    QString a = axis.toLower();
    if (a == "horizontal")
        return double(Input::key("right") || Input::key("d")) - double(Input::key("left") || Input::key("a"));
    if (a == "vertical")
        return double(Input::key("up") || Input::key("w")) - double(Input::key("down") || Input::key("s"));
    return 0;
}

QString DebugApi::str(const QJSValue& v) const
{
    if (v.isObject() && v.hasProperty("native"))
        return v.toString();
    if (v.isObject() && !v.isQObject() && !v.isCallable() && !v.isError()) {
        QJSValue json = m_rt->engine()->globalObject().property("JSON").property("stringify");
        QJSValue s = json.call({v});
        if (s.isString())
            return s.toString();
    }
    return v.toString();
}
void DebugApi::log(const QJSValue& v) const { Log::info(str(v)); }
void DebugApi::warn(const QJSValue& v) const { Log::warn(str(v)); }
void DebugApi::error(const QJSValue& v) const { Log::error(str(v)); }

double TimeApi::time() const { return m_rt->time; }
double TimeApi::deltaTime() const { return m_rt->deltaTime; }
int TimeApi::frameCount() const { return m_rt->frameCount; }

QString SceneApi::name() const { return m_rt->scene()->name; }
QJSValue SceneApi::find(const QString& name) { return m_rt->goValue(m_rt->scene()->find(name)); }
QJSValue SceneApi::findWithTag(const QString& tag)
{
    QList<GameObject*> all = m_rt->scene()->findAllWithTag(tag);
    return m_rt->goValue(all.isEmpty() ? nullptr : all.first());
}
QJSValue SceneApi::findAllWithTag(const QString& tag)
{
    QList<GameObject*> all = m_rt->scene()->findAllWithTag(tag);
    QJSValue arr = m_rt->engine()->newArray(uint(all.size()));
    for (int i = 0; i < all.size(); ++i)
        arr.setProperty(quint32(i), m_rt->goValue(all[i]));
    return arr;
}
QJSValue SceneApi::instantiate(const QJSValue& source, double x, double y)
{
    if (source.isString() && Prefab::isPrefabPath(source.toString()))
        return m_rt->goValue(m_rt->instantiatePrefab(source.toString(), QPointF(x, y)));
    GameObject* src = m_rt->fromValue(source);
    if (!src) {
        Log::warn("Scene.instantiate：找不到來源物件 " + source.toString());
        return QJSValue(QJSValue::NullValue);
    }
    return m_rt->goValue(m_rt->instantiate(src, QPointF(x, y)));
}
QJSValue SceneApi::create(const QString& name, double x, double y)
{
    return m_rt->goValue(m_rt->createObject(name, QPointF(x, y)));
}
void SceneApi::destroyObject(const QJSValue& go) { m_rt->requestDestroy(m_rt->fromValue(go)); }
void SceneApi::load(const QString& sceneName) { m_rt->requestLoad(sceneName); }
void SceneApi::reload() { m_rt->requestLoad(m_rt->scene()->name); }

double GameApi::width() const { return m_rt->gameSize().width(); }
double GameApi::height() const { return m_rt->gameSize().height(); }
void GameApi::quit() { m_rt->requestQuit(); }
double GameApi::random(double min, double max) const
{
    return min + QRandomGenerator::global()->generateDouble() * (max - min);
}

// ---------------------------------------------------------------- 新增的 API
bool InputApi::getMouseButtonUp(int b) const { return Input::mouseUp(b); }
double InputApi::mouseScreenX() const { return Input::mouseScreen.x(); }
double InputApi::mouseScreenY() const { return Input::mouseScreen.y(); }

double TimeApi::unscaledDeltaTime() const { return m_rt->unscaledDeltaTime; }
double TimeApi::timeScale() const { return m_rt->timeScale; }
void TimeApi::setTimeScale(double s) { m_rt->timeScale = std::max(0.0, s); }

double PhysicsApi::gravityX() const { return m_rt->physics().gravity.x(); }
double PhysicsApi::gravityY() const { return m_rt->physics().gravity.y(); }
void PhysicsApi::setGravityX(double v) { m_rt->physics().gravity.setX(v); }
void PhysicsApi::setGravityY(double v) { m_rt->physics().gravity.setY(v); }

QJSValue PhysicsApi::raycast(double x, double y, double dx, double dy, double maxDist, const QJSValue& ignore,
                             bool includeTriggers, int layerMask)
{
    RaycastHit hit;
    GameObject* ign = ignore.isUndefined() || ignore.isNull() ? nullptr : m_rt->fromValue(ignore);
    if (!Physics::raycast(m_rt->scene(), QPointF(x, y), QPointF(dx, dy), maxDist, hit, ign, includeTriggers, layerMask))
        return QJSValue(QJSValue::NullValue);
    QJSValue o = m_rt->engine()->newObject();
    o.setProperty("gameObject", m_rt->goValue(hit.go));
    o.setProperty("x", hit.point.x());
    o.setProperty("y", hit.point.y());
    o.setProperty("normalX", hit.normal.x());
    o.setProperty("normalY", hit.normal.y());
    o.setProperty("distance", hit.distance);
    return o;
}

QJSValue PhysicsApi::overlapPoint(double x, double y, int layerMask)
{
    QList<GameObject*> l = Physics::overlapPoint(m_rt->scene(), QPointF(x, y), layerMask);
    return m_rt->goValue(l.isEmpty() ? nullptr : l.first());
}

QJSValue PhysicsApi::overlapCircle(double x, double y, double r, int layerMask)
{
    QList<GameObject*> l = Physics::overlapCircle(m_rt->scene(), QPointF(x, y), r, layerMask);
    QJSValue arr = m_rt->engine()->newArray(uint(l.size()));
    for (int i = 0; i < l.size(); ++i)
        arr.setProperty(quint32(i), m_rt->goValue(l[i]));
    return arr;
}

int AudioApi::play(const QString& clip, double volume)
{
    return m_rt->audio()->play(m_rt->project()->assetAbs(clip), volume, false);
}

int AudioApi::playMusic(const QString& clip, double volume)
{
    stopMusic();
    m_music = m_rt->audio()->play(m_rt->project()->assetAbs(clip), volume, true);
    return m_music;
}

void AudioApi::stopMusic()
{
    if (m_music >= 0)
        m_rt->audio()->stop(m_music);
    m_music = -1;
}

void AudioApi::stop(int handle) { m_rt->audio()->stop(handle); }
void AudioApi::stopAll()
{
    m_rt->audio()->stopAll();
    m_music = -1;
}
void AudioApi::setVolume(int handle, double v) { m_rt->audio()->setVolume(handle, v); }

QString StorageApi::group() const { return "games/" + m_rt->project()->name; }

void StorageApi::setItem(const QString& key, const QJSValue& value)
{
    QSettings s("QtMiniEngine", "GameStorage");
    s.setValue(group() + "/" + key, value.toVariant());
}

QJSValue StorageApi::getItem(const QString& key, const QJSValue& def)
{
    QSettings s("QtMiniEngine", "GameStorage");
    QString k = group() + "/" + key;
    if (!s.contains(k))
        return def.isUndefined() ? QJSValue(QJSValue::NullValue) : def;
    QVariant v = s.value(k);
    // QSettings 在某些平台把數字存成字串 → 盡量還原成數字
    if (v.typeId() == QMetaType::QString) {
        bool ok = false;
        double d = v.toString().toDouble(&ok);
        if (ok)
            return QJSValue(d);
        if (v.toString() == "true" || v.toString() == "false")
            return QJSValue(v.toString() == "true");
    }
    return m_rt->engine()->toScriptValue(v);
}

bool StorageApi::hasItem(const QString& key)
{
    return QSettings("QtMiniEngine", "GameStorage").contains(group() + "/" + key);
}

void StorageApi::removeItem(const QString& key)
{
    QSettings("QtMiniEngine", "GameStorage").remove(group() + "/" + key);
}

void StorageApi::clear()
{
    QSettings("QtMiniEngine", "GameStorage").remove(group());
}

double ScreenApi::width() const { return m_rt->gameSize().width(); }
double ScreenApi::height() const { return m_rt->gameSize().height(); }
void ScreenApi::shake(double amount, double duration) { m_rt->shake(amount, duration); }
QJSValue ScreenApi::screenToWorld(double x, double y)
{
    QTransform view = Renderer::viewTransform(m_rt->cameraView(), m_rt->gameSize());
    QPointF w = view.inverted().map(QPointF(x, y));
    QJSValue o = m_rt->engine()->newObject();
    o.setProperty("x", w.x());
    o.setProperty("y", w.y());
    return o;
}

int PhysicsApi::layer(const QString& name) const { return m_rt->project()->layerIndex(name); }

int PhysicsApi::mask(const QJSValue& layers) const
{
    int m = 0;
    auto add = [&](const QJSValue& v) {
        int i = v.isNumber() ? v.toInt() : m_rt->project()->layerIndex(v.toString());
        if (i >= 0 && i < 8)
            m |= 1 << i;
    };
    if (layers.isArray()) {
        int n = layers.property("length").toInt();
        for (int i = 0; i < n; ++i)
            add(layers.property(quint32(i)));
    } else {
        add(layers);
    }
    return m;
}

static QColor parseColor(const QString& s)
{
    QColor c(s);
    return c.isValid() ? c : QColor(255, 80, 80);
}

void DrawApi::line(double x1, double y1, double x2, double y2, const QString& color, double width)
{
    if (!m_enabled) return;
    DebugShape d;
    d.kind = DebugShape::Line;
    d.a = QPointF(x1, y1);
    d.b = QPointF(x2, y2);
    d.color = parseColor(color);
    d.width = width;
    m_rt->debugShapes().append(d);
}

void DrawApi::rect(double x, double y, double w, double h, const QString& color, double width)
{
    if (!m_enabled) return;
    DebugShape d;
    d.kind = DebugShape::Rect;
    d.a = QPointF(x, y);
    d.b = QPointF(w, h);
    d.color = parseColor(color);
    d.width = width;
    m_rt->debugShapes().append(d);
}

void DrawApi::circle(double x, double y, double r, const QString& color, double width)
{
    if (!m_enabled) return;
    DebugShape d;
    d.kind = DebugShape::Circle;
    d.a = QPointF(x, y);
    d.radius = r;
    d.color = parseColor(color);
    d.width = width;
    m_rt->debugShapes().append(d);
}

void DrawApi::text(double x, double y, const QString& text, const QString& color)
{
    if (!m_enabled) return;
    DebugShape d;
    d.kind = DebugShape::Text;
    d.a = QPointF(x, y);
    d.text = text;
    d.color = parseColor(color);
    m_rt->debugShapes().append(d);
}

// ------------------------------------------------------------------ Profiler / 熱重載
void GameRuntime::recordRenderTime(double ms)
{
    if (!m_stats.isEmpty())
        m_stats.last().renderMs = ms;
}

QJSValue GameRuntime::scriptInstances(GameObject* go)
{
    QJSValue arr = m_engine->newArray();
    quint32 n = 0;
    for (auto& in : m_instances)
        if (in->go == go && in->obj.isObject())
            arr.setProperty(n++, in->obj);
    return arr;
}

int GameRuntime::reloadScript(const QString& relPath)
{
    QFile f(m_project->assetAbs(relPath));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    QString code = ScriptComponent::wrapSource(QString::fromUtf8(f.readAll()));
    int count = 0;
    for (auto& in : m_instances) {
        if (!in->go || in->comp->script != relPath)
            continue;
        QJSValue fresh = m_engine->evaluate(code, m_project->assetAbs(relPath), 0);
        if (fresh.isError() || !fresh.isObject()) {
            Log::error(QString("%1:%2  熱重載失敗：%3").arg(relPath).arg(fresh.property("lineNumber").toInt()).arg(fresh.toString()));
            return count;
        }
        bool hadState = in->obj.isObject();
        if (hadState) {
            // 保留舊物件的資料（欄位、執行中的狀態），只換掉函式
            QJSValueIterator it(in->obj);
            while (it.hasNext()) {
                it.next();
                if (!it.value().isCallable())
                    fresh.setProperty(it.name(), it.value());
            }
        } else {
            for (auto f2 = in->comp->fields.constBegin(); f2 != in->comp->fields.constEnd(); ++f2)
                fresh.setProperty(f2.key(), m_engine->toScriptValue(f2.value()));
            in->started = false;
        }
        in->obj = fresh;
        in->failed = false;
        bindComponents(*in);
        ++count;
    }
    if (count)
        Log::info(QString("已重新載入 %1（%2 個實例，保留執行狀態）").arg(relPath).arg(count));
    return count;
}
