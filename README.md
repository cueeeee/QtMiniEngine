# QtMiniEngine

QtMiniEngine is a 2D game engine written in C++17 with Qt 6. It provides a scene editor, a component-based object model, JavaScript scripting, a simple 2D physics system, and a build pipeline that packages a project as a standalone executable. Its workflow is modeled on Unity: create a project in the Project Hub, compose scenes from game objects and components, attach scripts, test in Play mode, and build.

## Contents

1. [Repository Layout](#1-repository-layout)
2. [Building and Running](#2-building-and-running)
3. [Feature Overview](#3-feature-overview)
4. [Components](#4-components)
5. [Prefabs](#5-prefabs)
6. [Scripting](#6-scripting)
7. [Building a Game](#7-building-a-game)
8. [Architecture](#8-architecture)
9. [Project Templates](#9-project-templates)
10. [Known Limitations](#10-known-limitations)

---

## 1. Repository Layout

```
QtMiniEngine/
├── CMakeLists.txt    Top-level build script
├── engine/           Engine core (static library shared by the editor and the player)
├── editor/           Editor application (QtMiniEditor)
├── player/           Runtime executable (QtMiniPlayer), copied into every built game
└── templates/        Project templates offered when a new project is created
```

A game project is a directory with the following structure:

```
MyGame/
├── project.json      Project settings (name, resolution, start scene, gravity)
├── scenes/*.scene    Scene files (JSON)
└── assets/           Sprites, scripts (.js), audio clips, and prefabs (.prefab)
```

---

## 2. Building and Running

### Requirements

| Dependency | Required | Purpose |
|---|---|---|
| Qt 6 Widgets | Yes | User interface and rendering |
| Qt 6 Qml | Yes | JavaScript engine (`QJSEngine`) |
| Qt 6 Multimedia | No | Audio playback; the engine builds without it and disables audio |
| CMake 3.21 or later | Yes | Build system |
| C++17 compiler | Yes | Clang, GCC, or MSVC |

### Steps

1. Open `CMakeLists.txt` in Qt Creator (File > Open File or Project).
2. Select a Qt 6 kit.
3. Build all targets. This produces `QtMiniEditor` and `QtMiniPlayer`.
4. Run `QtMiniEditor`.

From the command line:

```bash
cmake -B build
cmake --build build
```

### Project Hub

The editor starts in the Project Hub, which lists recently opened projects. From the Hub the user can:

- create a new project from a template (Empty 2D, Mini Platformer, or Space Shooter);
- add an existing project by selecting a directory that contains `project.json`;
- open a listed project, or remove it from the list without deleting any files.

Within the editor, File > Project Hub returns to the Hub. A project can also be opened directly with `QtMiniEditor /path/to/project`.

---

## 3. Feature Overview

The table below maps Unity concepts to their counterparts in QtMiniEngine.

| Unity | QtMiniEngine |
|---|---|
| Unity Hub and project templates | Project Hub |
| Hierarchy window | Hierarchy panel with drag-and-drop parenting, search, context menu, copy and paste |
| Inspector window | Inspector panel generated from component properties; numeric fields support drag-to-adjust |
| Scene view | Scene view with move (W), rotate (E), and scale (R) tools, grid snapping, and frame selection (F) |
| Game view, Play / Pause / Step | Game view with frame-rate display |
| Inspection during Play mode | Hierarchy and Inspector reflect the running scene; edits are discarded when Play mode stops |
| Project window | Project panel with thumbnails; assets can be dragged into the scene |
| Console | Console panel; double-clicking a script error opens the script at the reported line |
| Undo / Redo | Scene snapshots via `QUndoStack`; consecutive edits to one field are merged |
| Prefabs | Prefab assets with Apply, Revert, and Unpack |
| Multiple scenes, `SceneManager.LoadScene` | Multiple scenes, `Scene.load()` |
| C# `MonoBehaviour` with public fields | JavaScript scripts; top-level fields appear in the Inspector |
| `Rigidbody2D`, `BoxCollider2D`, `CircleCollider2D`, triggers | Equivalent components and collision callbacks |
| `Physics2D.Raycast`, `OverlapPoint`, `OverlapCircle` | `Physics.raycast()`, `overlapPoint()`, `overlapCircle()` |
| Sprite sheet animation | `SpriteAnimator` component |
| Particle System | `ParticleSystem` component |
| `AudioSource` | `AudioSource` component and `Audio` API |
| UI Button, Image, Text | `UIButton`, screen-space `SpriteRenderer`, screen-space `TextRenderer` |
| `PlayerPrefs` | `Storage` API |
| `Time.timeScale`, camera shake | `Time.timeScale`, `Screen.shake()` |
| Project Settings | Resolution, start scene, gravity, pixel-art filtering |
| Build Settings, Build and Run | Build dialog; macOS and Windows dependencies are deployed automatically |

### Coordinate System

World coordinates follow Unity's 2D conventions: one unit equals one pixel, the Y axis points up, and positive rotation is counterclockwise. Screen-space (UI) elements use pixel coordinates with the origin at the top-left corner and the Y axis pointing down; the position of a UI element denotes its top-left corner.

---

## 4. Components

| Component | Description |
|---|---|
| `Transform` | Position, rotation (degrees), and scale. Present on every game object and cannot be removed. |
| `SpriteRenderer` | Draws an image or a primitive shape (rectangle, ellipse, triangle) with color, size, flipping, and sorting order. `Columns`, `Rows`, and `Frame` select a cell of a sprite sheet. With `Screen Space` enabled it acts as a UI image. |
| `SpriteAnimator` | Plays sprite-sheet animations. `Clips` defines named frame ranges, for example `idle:0, run:1-4, jump:5`; `Clip` selects the active clip. |
| `TextRenderer` | Draws text in world space, or in screen space as UI text. |
| `UIButton` | A screen-space button with normal, hover, and pressed colors. On click it calls a method on a script of the target object, or performs the built-in actions `load:<SceneName>` and `quit`. |
| `Rigidbody2D` | Dynamic or kinematic body with gravity scale, linear drag, bounciness, and velocity. |
| `BoxCollider2D` | Axis-aligned box collider; may be a trigger. |
| `CircleCollider2D` | Circle collider; may be a trigger. |
| `ParticleSystem` | Emits particles with configurable rate, burst, lifetime, speed, direction, spread, gravity, and size and color interpolation. |
| `AudioSource` | Plays an audio clip with volume, looping, and play-on-start options. |
| `Camera` | Background color and zoom. The first active camera in the scene is used for rendering. |
| `Script` | Attaches a JavaScript file. A game object may have several scripts. |

---

## 5. Prefabs

A prefab is a reusable game object, including its children, components, and script field values, stored as a `.prefab` file.

- **Create**: right-click an object in the Hierarchy and choose Create Prefab, or use the Save as Prefab button in the Inspector. The file is written to `assets/prefabs/`.
- **Instantiate in the editor**: drag a `.prefab` file from the Project panel into the Scene view, or double-click it. Prefab instances are shown in blue in the Hierarchy.
- **Apply**: writes the instance back to the prefab file and updates every other instance in the open scene. The root transform of each instance is preserved.
- **Revert**: replaces the instance with the prefab contents, preserving its root transform.
- **Unpack**: removes the link between the instance and the prefab.
- **Instantiate from a script**: `Scene.instantiate("prefabs/Bullet.prefab", x, y)`.

---

## 6. Scripting

A script is a JavaScript file whose content is a single object literal. Top-level numeric, boolean, and string fields are exposed in the Inspector and can be overridden per game object, analogous to public fields of a C# `MonoBehaviour`.

```js
// assets/scripts/Player.js
{
    speed: 320,          // Exposed in the Inspector
    jumpForce: 780,

    start() { },

    update(dt) {
        this.rigidbody.vx = Input.getAxis("Horizontal") * this.speed;
        if (Input.getKeyDown("space") && this.rigidbody.isGrounded)
            this.rigidbody.vy = this.jumpForce;
    },

    onTriggerEnter(other) {
        if (other.tag === "Coin")
            other.destroy();
    }
}
```

### Lifecycle Methods

| Method | Invoked |
|---|---|
| `start()` | Once, before the first `update` |
| `update(dt)` | Every frame; `dt` is the scaled frame time in seconds |
| `lateUpdate(dt)` | Every frame, after physics; suitable for camera control |
| `onCollisionEnter(other)`, `onCollisionExit(other)` | When a solid contact begins or ends |
| `onTriggerEnter(other)`, `onTriggerExit(other)` | When a trigger overlap begins or ends |
| `onClick(button)` | When a `UIButton` targeting this object is clicked (the method name is configurable) |

### Members of `this`

| Member | Type |
|---|---|
| `this.gameObject` | The owning game object |
| `this.transform` | `Transform` |
| `this.sprite` | `SpriteRenderer`, if present |
| `this.rigidbody` | `Rigidbody2D`, if present |
| `this.collider` | `BoxCollider2D`, if present |
| `this.text` | `TextRenderer`, if present |
| `this.camera` | `Camera`, if present |

Every component property is readable and writable from a script, for example `this.sprite.color = "#ff0000"` or `this.transform.x += 5`. Additional script-only properties include `transform.x`, `transform.y`, `rigidbody.vx`, `rigidbody.vy`, and the read-only `rigidbody.isGrounded`.

### Game Objects

Game objects returned by `this.gameObject`, collision callbacks, and `Scene.find()` provide `name`, `tag`, `active`, `x`, `y`, `alive`, `transform`, `destroy()`, `getComponent(type)`, `addComponent(type)`, `getScript(fileName)`, and `getParent()`.

Some components accept commands through properties:

| Statement | Effect |
|---|---|
| `getComponent("SpriteAnimator").clip = "run"` | Switches the active animation clip |
| `getComponent("ParticleSystem").emit = 30` | Emits 30 particles immediately |
| `getComponent("AudioSource").play = true` | Starts playback |

### Global Objects

| Object | Members |
|---|---|
| `Input` | `getKey(name)`, `getKeyDown(name)`, `getKeyUp(name)`, `getAxis("Horizontal" \| "Vertical")`, `getMouseButton(i)`, `getMouseButtonDown(i)`, `getMouseButtonUp(i)`, `mouseX`, `mouseY` (world), `mouseScreenX`, `mouseScreenY` (screen) |
| `Scene` | `name`, `find(name)`, `findWithTag(tag)`, `findAllWithTag(tag)`, `instantiate(source, x, y)`, `create(name, x, y)`, `destroy(obj)`, `load(sceneName)`, `reload()` |
| `Time` | `time`, `deltaTime`, `unscaledDeltaTime`, `timeScale` (writable), `frameCount` |
| `Physics` | `raycast(x, y, dirX, dirY, maxDistance, ignore)`, `overlapPoint(x, y)`, `overlapCircle(x, y, r)`, `gravityX`, `gravityY` |
| `Audio` | `play(clip, volume)`, `playMusic(clip, volume)`, `stopMusic()`, `stop(handle)`, `stopAll()` |
| `Storage` | `setItem(key, value)`, `getItem(key, defaultValue)`, `hasItem(key)`, `removeItem(key)`, `clear()` |
| `Screen` | `width`, `height`, `shake(amount, duration)`, `screenToWorld(x, y)` |
| `Debug` | `log(value)`, `warn(value)`, `error(value)`; `console.log` is also available |
| `Game` | `width`, `height`, `quit()`, `random(min, max)` |
| `Mathf` | `clamp(v, a, b)`, `lerp(a, b, t)`, `moveTowards(current, target, maxDelta)`, `distance(x1, y1, x2, y2)` |
| `GameData` | An empty object that persists across scene loads for the lifetime of the process |

`Scene.instantiate()` accepts a game object, the name of a game object (typically an inactive template), or a prefab path. `Physics.raycast()` returns `{ gameObject, x, y, normalX, normalY, distance }` or `null`. `Storage` persists data across application runs.

Key names are `a`–`z`, `0`–`9`, `left`, `right`, `up`, `down`, `space`, `enter`, `escape`, `shift`, `ctrl`, and `tab`.

The editor provides the same reference under Help > Script API.

---

## 7. Building a Game

Open File > Build Settings, set the game name, resolution, start scene, and output directory, and select Build.

| Platform | Output |
|---|---|
| macOS | `<Name>.app`. `macdeployqt` embeds the Qt frameworks and the bundle is signed ad hoc. |
| Windows | `<Name>/<Name>.exe`. `windeployqt` copies the required DLLs, so the directory runs on machines without Qt. |
| Linux | An executable and a `game/` directory. Qt 6 must be installed on the target machine. |

A built game consists of a copy of `QtMiniPlayer` together with the project data (`project.json`, `scenes/`, `assets/`). The player runs the same `GameRuntime` class that the editor uses in Play mode, so behavior in the editor and in the built game is identical.

macOS may block an unsigned application downloaded from another machine on first launch; it can be opened via the Open item of its context menu.

---

## 8. Architecture

```
engine (MiniEngineCore)
  Scene ── owns ──> GameObject ── composed of ──> Component (abstract)
                     parent / children              ├── Transform
                                                    ├── SpriteRenderer, SpriteAnimator, TextRenderer, UIButton
                                                    ├── Rigidbody2D, BoxCollider2D, CircleCollider2D
                                                    ├── Camera, ParticleSystem, AudioSource
                                                    └── ScriptComponent ──> .js file
  GameRuntime ──> Physics, Renderer, Input, AudioSystem, QJSEngine (ScriptApi)
  GameView (QWidget) displays a GameRuntime

editor: ProjectHub, MainWindow, SceneView, HierarchyPanel, InspectorPanel,
        ScriptEditor, Builder, BuildDialog, ProjectSettingsDialog
player: main.cpp (PlayerWindow derives from GameView)
```

### Frame Order

Each call to `GameRuntime::tick()` performs the following steps:

1. UI button input
2. Script `update`
3. Physics, in fixed sub-steps of at most 1/120 s, followed by collision and trigger callbacks
4. Script `lateUpdate`
5. Animators, particle systems, and audio sources
6. Deferred destruction of game objects
7. Deferred scene loading

### Design Principles

| Principle or pattern | Application | Location |
|---|---|---|
| Inheritance and polymorphism | All components derive from `Component` and override `typeName()`, `properties()`, and serialization | `Component.h`, `Components.h` |
| Composition over inheritance | A game object's behavior is defined entirely by its components | `GameObject.h` |
| Reflection | Components describe their fields as `Property` objects; the Inspector, serialization, and script access are derived from these descriptions | `Property.h` |
| Factory | `ComponentRegistry` creates components by type name | `Component.cpp` |
| Command | Undo and redo are implemented with `QUndoCommand` scene snapshots | `MainWindow.cpp` |
| Proxy | `GameObjectProxy` and `ComponentProxy` expose C++ objects to JavaScript and are invalidated when their targets are destroyed | `ScriptApi.h`, `GameRuntime.cpp` |
| Observer | Qt signals connect the log to the Console and runtime frames to view repaints | `Log.h`, `GameView.cpp` |
| Prototype | Prefabs are cloned from a stored JSON prototype | `Prefab.cpp` |
| Facade | `AudioSystem` hides the choice between `QSoundEffect` and `QMediaPlayer` | `Audio.cpp` |
| RAII | `std::unique_ptr` owns game objects and components | `Scene.cpp`, `GameObject.cpp` |

### Adding a Component

1. Declare a class derived from `Component` in `Components.h` and implement `properties()`.
2. Register it in `ComponentRegistry::registerBuiltins()`.
3. Use it in `GameRuntime`, `Renderer`, or `Physics` as appropriate.

The Inspector, serialization, undo, and script access (`getComponent("MyComponent").field`) require no further changes.

---

## 9. Project Templates

Each subdirectory of `templates/` is a template; an optional `preview.png` is shown in the Project Hub. Any project can be turned into a template by copying it into this directory.

| Template | Description |
|---|---|
| Empty 2D | A scene containing a single camera. |
| Mini Platformer | A side-scrolling platformer with a main menu built from UI buttons, an animated player character, coin and enemy prefabs, particle effects, sound effects, camera shake, a moving platform, a physics-driven ball, and a best time saved with `Storage`. |
| Space Shooter | A top-down shooter without gravity. Bullets, asteroids, and explosions are prefabs; it uses circle colliders, particle effects for the star field and engine exhaust, progressive difficulty, pausing via `Time.timeScale`, a game-over panel, and a saved high score. |

---

## 10. Known Limitations

- Box colliders are axis-aligned and do not rotate with their objects.
- Collisions between two dynamic bodies do not exchange momentum; each treats the other as static.
- Nested prefabs and per-property prefab overrides are not supported; Apply synchronizes the entire object.
- Tilemaps, line renderers, animation curves, and multiple cameras are not implemented.
