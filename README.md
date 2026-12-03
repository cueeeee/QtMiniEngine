# QtMiniEngine — 用 Qt 6 / C++ 寫的簡易 2D 遊戲引擎

仿 Unity 的工作流程：**Project Hub → 場景編輯器 → 掛元件 / Prefab → 寫腳本 → 按 Play 測試 → 一鍵打包成獨立遊戲**。

```
QtMiniEngine/
├── CMakeLists.txt        ← 用 Qt Creator 開這個
├── engine/               ← 引擎核心（編輯器與遊戲共用的 static library）
├── editor/               ← 編輯器 QtMiniEditor
├── player/               ← 遊戲執行檔 QtMiniPlayer（打包時被複製成你的遊戲）
└── templates/            ← 專案範本（建立新專案時選用）：Platformer、SpaceShooter
```

---

## 1. 建置與執行（macOS / Windows 都一樣）

1. 開啟 **Qt Creator** → File ▸ Open File or Project → 選 `QtMiniEngine/CMakeLists.txt`
2. Kit 選 **Qt 6.x**（需要 *Qt Widgets*、*Qt Qml*；有 *Qt Multimedia* 才有音效，沒有也能編譯）
3. Build 全部（會產生 `QtMiniEditor` 與 `QtMiniPlayer`）→ 執行 **QtMiniEditor**

### 啟動畫面：Project Hub
編輯器一打開是 **Project Hub**（類似 Unity Hub），不會自動開任何遊戲：
- 左邊 **＋ 新增專案** → 選範本：**空白 2D 專案** / **Mini Platformer** / **Space Shooter** → 輸入名稱與位置 → 建立
- **加入現有專案**：選一個有 `project.json` 的資料夾
- 中間列出最近開過的專案，雙擊開啟；「從清單移除」不會刪檔案
- 編輯器裡 File ▸ **Project Hub…** 可以隨時回來切換專案

範本放在 `templates/` 資料夾（每個子資料夾就是一個範本，`preview.png` 是預覽圖），你也可以把自己的專案複製進去當範本。

> 命令列也可以直接開某個專案：`QtMiniEditor /path/to/project`

---

## 2. 對應 Unity 的功能

| Unity | QtMiniEngine |
|---|---|
| Unity Hub、專案範本 | ✅ Project Hub |
| Hierarchy（拖曳改父子、搜尋、右鍵選單、複製 / 貼上） | ✅ |
| Inspector（自動列出元件欄位、拖曳標籤調數值、Add Component 分類選單、Reset） | ✅ |
| Scene View（移動 / 旋轉 / 縮放工具、格點吸附、UI 元素可直接拖曳、粒子預覽） | ✅ W / E / R、F 對焦 |
| Game View、Play / Pause / Step、FPS 顯示 | ✅ |
| **Play 模式即時 Hierarchy / Inspector**（看得到執行中產生的物件、可即時改數值，停止後還原） | ✅ |
| Project 視窗（縮圖、雙擊開啟、拖圖片 / Prefab / 腳本 / 音效進場景） | ✅ |
| Console（雙擊錯誤 → 跳到腳本那一行） | ✅ |
| Undo / Redo、Duplicate、Copy / Paste（可跨場景） | ✅ |
| **Prefab**（存成資源、拖進場景、Apply / Revert / Unpack、腳本 instantiate） | ✅ |
| 多場景、SceneManager.LoadScene | ✅ |
| C# MonoBehaviour（public 欄位顯示在 Inspector） | ✅ JavaScript 腳本 |
| Rigidbody2D / BoxCollider2D / **CircleCollider2D** / Trigger / 碰撞事件 | ✅ |
| **Physics2D.Raycast / OverlapPoint / OverlapCircle** | ✅ |
| SpriteRenderer、**Sprite Sheet 動畫（Animator）** | ✅ |
| **Particle System** | ✅ |
| **AudioSource / 音效 / 背景音樂** | ✅（需 Qt Multimedia） |
| **UI：Button、Image、Text** | ✅ |
| **PlayerPrefs** | ✅ `Storage` |
| Time.timeScale、Camera Shake | ✅ |
| Project Settings（解析度、重力、像素風） | ✅ |
| Build Settings / Build And Run | ✅ ⌘B |

### 內建元件
| 元件 | 用途 |
|---|---|
| Transform | position、rotation（逆時針為正）、scale |
| SpriteRenderer | 圖片或形狀、顏色、大小、翻轉、排序；**Sheet Columns / Rows / Frame**（Sprite Sheet）；Screen Space = UI 圖片 |
| SpriteAnimator | 播放 Sprite Sheet。`Clips` 寫 `idle:0, run:1-4, jump:5`，`Clip` 設目前動畫 |
| TextRenderer | 世界文字，或勾 Screen Space 變 UI 文字 |
| UIButton | 螢幕上的按鈕（hover / pressed 顏色），點擊呼叫腳本方法，或 `load:場景名` / `quit` |
| Rigidbody2D | Dynamic / Kinematic、重力倍率、阻力、彈性、速度 |
| BoxCollider2D / CircleCollider2D | 碰撞形狀，Is Trigger |
| ParticleSystem | 噴發速率、Burst、壽命、速度、方向、散布、重力、大小 / 顏色漸變 |
| AudioSource | 音效片段、音量、循環、Play On Start |
| Camera | 背景色、縮放 |
| Script | 掛 `.js` 腳本（可多個） |

座標系跟 Unity 2D 一樣：**1 單位 = 1 像素，Y 軸向上**。UI（Screen Space）用螢幕像素，左上為原點、Y 向下，位置 = 元素左上角。

### Prefab
- Hierarchy 右鍵 ▸ **Create Prefab…**（或 Inspector 的「存成 Prefab」）→ 存到 `assets/prefabs/名稱.prefab`
- 從 Project 面板把 `.prefab` 拖進 Scene，或雙擊 → 產生實例（Hierarchy 顯示為藍色）
- Inspector 上 **Apply**：把修改存回 Prefab 並同步場景中所有實例；**Revert**：恢復；**Unpack**：解除連結
- 腳本：`Scene.instantiate("prefabs/Bullet.prefab", x, y)`

---

## 3. 寫腳本

腳本是一個 JavaScript 物件。頂層的數字 / 布林 / 字串欄位會出現在 Inspector 上（像 C# 的 public 欄位），可以每個物件分別調整。

```js
// assets/scripts/Player.js
{
    speed: 320,          // ← Inspector 會顯示這個欄位
    jumpForce: 780,

    start() { },

    update(dt) {
        this.rigidbody.vx = Input.getAxis("Horizontal") * this.speed;
        if (Input.getKeyDown("space") && this.rigidbody.isGrounded)
            this.rigidbody.vy = this.jumpForce;
    },

    onTriggerEnter(other) {
        if (other.tag === "Coin") other.destroy();
    }
}
```

| 生命週期 | 說明 |
|---|---|
| `start()` | 第一次 update 前呼叫一次 |
| `update(dt)` | 每幀（dt 單位為秒） |
| `lateUpdate(dt)` | 物理之後，適合攝影機跟隨 |
| `onCollisionEnter/Exit(other)` | 實體碰撞 |
| `onTriggerEnter/Exit(other)` | 進入 / 離開 Trigger |

**this 上可用**：`gameObject`、`transform`、`sprite`、`rigidbody`、`collider`、`text`、`camera`
（元件的每個欄位都能直接讀寫，例如 `this.sprite.color = "#ff0000"`、`this.transform.x += 5`）

**全域物件**：
- `Input`：`getKey("left")`、`getKeyDown("space")`、`getKeyUp()`、`getAxis("Horizontal")`、`getMouseButton(0)`、`getMouseButtonDown(0)`、`getMouseButtonUp(0)`、`mouseX/mouseY`（世界）、`mouseScreenX/Y`（螢幕）
- `Scene`：`find(name)`、`findWithTag(tag)`、`findAllWithTag(tag)`、`instantiate(物件 / 名稱 / "prefabs/X.prefab", x, y)`、`create(name, x, y)`、`destroy(obj)`、`load(場景名)`、`reload()`
- `Time`：`time`、`deltaTime`、`unscaledDeltaTime`、`timeScale`（可設定：0 暫停、0.3 慢動作）、`frameCount`
- `Physics`：`raycast(x, y, dirX, dirY, maxDist, 忽略物件)` → `{gameObject, x, y, normalX, normalY, distance}` 或 `null`、`overlapPoint(x, y)`、`overlapCircle(x, y, r)`、`gravityX/Y`
- `Audio`：`play("audio/jump.wav", 音量)`、`playMusic(clip, 音量)`、`stopMusic()`、`stop(handle)`、`stopAll()`
- `Storage`（永久保存，像 PlayerPrefs）：`setItem(key, value)`、`getItem(key, 預設值)`、`hasItem`、`removeItem`、`clear()`
- `Screen`：`width`、`height`、`shake(強度, 秒數)`、`screenToWorld(x, y)`
- `Debug`：`log()`、`warn()`、`error()`（`console.log` 也可以）
- `Game`：`width`、`height`、`quit()`、`random(min, max)`
- `Mathf`：`clamp`、`lerp`、`moveTowards`、`distance`
- `GameData`：跨場景保存資料的空物件（例如分數）

GameObject（`this.gameObject`、`other`、`Scene.find()` 的回傳值）：
`name`、`tag`、`active`、`x`、`y`、`alive`、`transform`、`destroy()`、`getComponent("SpriteRenderer")`、`addComponent("Rigidbody2D")`、`getScript("Player")`、`getParent()`

元件也能直接控制：`getComponent("SpriteAnimator").clip = "run"`、`getComponent("ParticleSystem").emit = 30`、`getComponent("AudioSource").play = true`。

UIButton 被按下時呼叫目標物件腳本上的 `onClick(button)`（方法名稱可以在 Inspector 改）。

完整說明也在編輯器的 **Help ▸ Script API**。

---

## 4. 打包遊戲（Build）

File ▸ **Build Settings…**（⇧⌘B）設定遊戲名稱、解析度、起始場景、輸出資料夾 → **Build**。

- **macOS**：產生 `遊戲名稱.app`，自動執行 `macdeployqt` 把 Qt Framework 放進去並做 ad-hoc 簽章，可以直接雙擊執行、壓縮後給別人。
- **Windows**：產生 `遊戲名稱/遊戲名稱.exe`，自動執行 `windeployqt` 複製 DLL，整個資料夾可以帶到沒裝 Qt 的電腦執行。
- **Linux**：產生執行檔與 `game/` 資料夾（目標電腦需要 Qt 6）。

原理：遊戲執行檔就是 `QtMiniPlayer`，它啟動時讀取旁邊的 `game/` 資料夾（`project.json`、`scenes/`、`assets/`），跑的是跟編輯器 Play 模式**完全相同**的 `GameRuntime`。

> 在 macOS 第一次打開別人傳來的 .app 若被擋，右鍵 ▸ 打開 即可。

---

## 5. 架構（OOP 設計重點）

```
                ┌──────────────── engine（MiniEngineCore）────────────────┐
  Scene ──擁有──▶ GameObject ──組合──▶ Component（抽象類別）               │
                 │  parent / children   ├─ Transform                      │
                 │                      ├─ SpriteRenderer / TextRenderer  │
                 │                      ├─ Rigidbody2D / BoxCollider2D    │
                 │                      ├─ Camera                         │
                 │                      └─ ScriptComponent ──▶ .js 檔     │
  GameRuntime ──▶ Physics、Renderer、Input、QJSEngine（ScriptApi）         │
  GameView（QWidget）顯示 GameRuntime                                      │
                └──────────────────────────────────────────────────────────┘
  editor：ProjectHub、MainWindow、SceneView、HierarchyPanel、InspectorPanel、ScriptEditor、Builder、ProjectSettingsDialog
  player：main.cpp（PlayerWindow : GameView）
```

| 設計 | 位置 |
|---|---|
| **繼承 + 多型**：所有元件繼承 `Component`，覆寫 `typeName()`、`properties()`、`toJson()` | `Component.h`、`Components.h` |
| **組合（Composition over Inheritance）**：GameObject 的功能完全由元件組合而成 | `GameObject.h` |
| **反射（Property 描述）**：元件把欄位描述成 `Property`，Inspector、存檔、腳本存取都自動完成，新增元件不用改編輯器 | `Property.h` |
| **Factory 模式**：`ComponentRegistry` 依名稱建立元件 | `Component.cpp` |
| **Command 模式**：Undo / Redo 用 `QUndoCommand` 保存場景快照，連續拖曳自動合併 | `MainWindow.cpp` |
| **Proxy 模式**：`GameObjectProxy` / `ComponentProxy` 把 C++ 物件安全地暴露給 JavaScript | `ScriptApi.h` |
| **Observer**：`Log` signal → Console、`GameRuntime::frameFinished` → GameView 重繪 | `Log.h`、`GameView.cpp` |
| **RAII / 所有權**：`std::unique_ptr` 管理物件與元件，刪除物件時一併失效腳本參照 | `Scene.cpp`、`GameRuntime.cpp` |
| **Prototype 模式**：Prefab 以 JSON 原型複製出新物件 | `Prefab.cpp` |
| **Facade**：`AudioSystem` 把 QSoundEffect / QMediaPlayer 包成單一介面，沒有 Multimedia 時自動停用 | `Audio.cpp` |
| **State 同步**：Play 模式下 `MainWindow::scene()` 切換到執行中的場景，所有面板自動顯示即時狀態 | `MainWindow.cpp` |

### 新增一個元件只要三步
1. 在 `Components.h` 宣告 `class MyComp : public Component`，寫欄位與 `properties()`
2. 在 `ComponentRegistry::registerBuiltins()` 註冊
3. 在 `GameRuntime` / `Renderer` / `Physics` 使用它

Inspector、存讀檔、Undo、腳本存取（`getComponent("MyComp").欄位`）全部自動支援。

---

## 6. 目前的限制 / 可以延伸的方向
- 方塊碰撞盒不隨旋轉（AABB）；動態物體互撞時不做動量交換
- Prefab 沒有「巢狀 Prefab」與逐欄位覆寫（Apply 會整個同步）
- 還沒有 Tilemap、Line Renderer、Animation 曲線、多攝影機

## 範本內容（templates/）
- **Mini Platformer**：主選單（UI 按鈕）→ 關卡 → 過關畫面。機器人角色有 idle / run / jump 動畫，金幣與敵人是 Prefab，吃金幣 / 踩敵人有粒子與音效、畫面震動，移動平台、會彈跳的球，最佳時間用 Storage 永久保存。
- **Space Shooter**：無重力俯視角射擊。子彈 / 隕石 / 爆炸都是 Prefab，圓形碰撞，粒子星空與噴射火焰，越來越難的隕石生成，Esc 用 `Time.timeScale` 暫停，Game Over 面板，最高分保存。
