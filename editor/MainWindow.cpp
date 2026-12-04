#include "MainWindow.h"
#include "AssetIcons.h"
#include "Assets.h"
#include "BuildDialog.h"
#include "Builder.h"
#include "GameRuntime.h"
#include "GameView.h"
#include "HierarchyPanel.h"
#include "InspectorPanel.h"
#include "Log.h"
#include "Prefab.h"
#include "ProjectHub.h"
#include "ProjectSettingsDialog.h"
#include "SceneView.h"
#include "TilePalette.h"
#include "ProfilerPanel.h"
#include "ScriptEditor.h"
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolBar>
#include <QTreeView>
#include <QUndoStack>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>

// ================================================================== Undo：整個場景的快照
namespace {
class SnapshotCommand : public QUndoCommand {
public:
    SnapshotCommand(MainWindow* w, const QString& text, QJsonObject before, QJsonObject after, QString tag)
        : QUndoCommand(text), m_w(w), m_before(std::move(before)), m_after(std::move(after)), m_tag(std::move(tag)) {}
    void undo() override { m_w->restoreScene(m_before); }
    void redo() override
    {
        if (m_first) {   // push 時已經套用過了
            m_first = false;
            return;
        }
        m_w->restoreScene(m_after);
    }
    int id() const override { return m_tag.isEmpty() ? -1 : 4242; }
    bool mergeWith(const QUndoCommand* other) override
    {
        auto* o = static_cast<const SnapshotCommand*>(other);
        if (o->m_tag != m_tag)
            return false;
        m_after = o->m_after;   // 連續拖曳同一個欄位 → 合併成一步
        return true;
    }

private:
    MainWindow* m_w;
    QJsonObject m_before, m_after;
    QString m_tag;
    bool m_first = true;
};

const char* kScriptTemplate = R"JS(// %1.js
// 腳本是一個物件 { ... }。頂層的 數字 / 布林 / 字串 欄位會顯示在 Inspector，可以在編輯器中調整。
// 可用：this.gameObject、this.transform、this.sprite、this.rigidbody、this.collider、this.text
//       Input、Time、Scene、Physics、Audio、Storage、Screen、Debug、Game、Mathf（說明：Help ▸ Script API）
{
    speed: 200,

    start() {
        Debug.log("Hello from " + this.gameObject.name);
    },

    update(dt) {
        this.transform.x += Input.getAxis("Horizontal") * this.speed * dt;
        this.transform.y += Input.getAxis("Vertical") * this.speed * dt;
    },

    onTriggerEnter(other) {
        // Debug.log("碰到 " + other.name);
    }
}
)JS";

const char* kClipboardKey = "qtminiengine-object";

void revealInFileManager(const QString& path)
{
#if defined(Q_OS_MACOS)
    QProcess::startDetached("open", {"-R", path});
#elif defined(Q_OS_WIN)
    QProcess::startDetached("explorer", {"/select,", QDir::toNativeSeparators(path)});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}
}

// ================================================================== 建構
MainWindow::MainWindow()
{
    m_undo = new QUndoStack(this);
    buildUi();
    buildMenus();
    connectLog();
    connect(m_undo, &QUndoStack::cleanChanged, this, &MainWindow::updateTitle);
    m_liveTimer.setInterval(200);
    connect(&m_liveTimer, &QTimer::timeout, this, &MainWindow::liveTick);
    resize(1500, 900);
    updateTitle();
}

MainWindow::~MainWindow()
{
    delete m_runtime;
    m_runtime = nullptr;
    Project::setCurrent(nullptr);
}

Scene* MainWindow::scene()
{
    return m_runtime ? m_runtime->scene() : &m_scene;
}

void MainWindow::buildUi()
{
    setDockNestingEnabled(true);

    // ---- 中央：Scene / Game / 腳本分頁
    auto* center = new QWidget;
    auto* cl = new QVBoxLayout(center);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(0);
    m_playBanner = new QLabel("▶  Play 模式 —— 在這裡做的修改，按 Stop 後都會還原");
    m_playBanner->setAlignment(Qt::AlignCenter);
    m_playBanner->setStyleSheet("background:#6b4f12;color:#ffe08a;padding:4px;font-weight:bold;");
    m_playBanner->hide();
    cl->addWidget(m_playBanner);
    m_tabs = new QTabWidget;
    m_tabs->setTabsClosable(true);
    m_tabs->setDocumentMode(true);
    m_sceneView = new SceneView(this);
    m_gameView = new GameView;
    m_gameView->showStats = true;
    m_tabs->addTab(m_sceneView, "🎬 Scene");
    m_tabs->addTab(m_gameView, "🎮 Game");
    for (int i = 0; i < 2; ++i) {
        m_tabs->tabBar()->setTabButton(i, QTabBar::RightSide, nullptr);
        m_tabs->tabBar()->setTabButton(i, QTabBar::LeftSide, nullptr);
    }
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int i) {
        auto* ed = qobject_cast<ScriptEditor*>(m_tabs->widget(i));
        if (!ed)
            return;
        if (ed->document()->isModified()) {
            auto r = QMessageBox::question(this, "儲存腳本", "腳本已修改，要儲存嗎？",
                                           QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
            if (r == QMessageBox::Cancel)
                return;
            if (r == QMessageBox::Save)
                ed->save();
        }
        m_tabs->removeTab(i);
        ed->deleteLater();
    });
    cl->addWidget(m_tabs);
    setCentralWidget(center);

    // ---- 左：Hierarchy
    m_hierarchy = new HierarchyPanel;
    auto* hierDock = new QDockWidget("Hierarchy", this);
    hierDock->setObjectName("HierarchyDock");
    hierDock->setWidget(m_hierarchy);
    addDockWidget(Qt::LeftDockWidgetArea, hierDock);
    connect(m_hierarchy, &HierarchyPanel::selectionChanged, this, [this](quint64 id) { select(id); });
    connect(m_hierarchy, &HierarchyPanel::renameRequested, this, [this](quint64 id, const QString& name) {
        GameObject* go = scene()->findById(id);
        if (!go || name.isEmpty() || go->name == name) {
            refresh(RefreshHierarchy);
            return;
        }
        modify("Rename", [go, name] { go->name = name; }, {}, RefreshHierarchy | RefreshInspector);
    });
    connect(m_hierarchy, &HierarchyPanel::moveRequested, this, [this](quint64 id, quint64 parentId, int index) {
        if (isPlaying())
            return;
        GameObject* go = m_scene.findById(id);
        GameObject* parent = parentId ? m_scene.findById(parentId) : nullptr;
        if (!go || go == parent || (parent && Scene::isAncestor(go, parent))) {
            refresh(RefreshHierarchy);
            return;
        }
        modify("Reparent", [this, go, parent, index] { m_scene.setParent(go, parent, index); });
    });
    connect(m_hierarchy, &HierarchyPanel::contextMenuRequested, this, &MainWindow::hierarchyContextMenu);

    // ---- 右：Inspector
    m_inspector = new InspectorPanel(this);
    auto* inspDock = new QDockWidget("Inspector", this);
    inspDock->setObjectName("InspectorDock");
    inspDock->setWidget(m_inspector);
    addDockWidget(Qt::RightDockWidgetArea, inspDock);

    // ---- 下：Project（資源）
    m_fsModel = new QFileSystemModel(this);
    m_fsModel->setReadOnly(false);
    m_icons = new AssetIconProvider;
    m_fsModel->setIconProvider(m_icons);
    m_assetsView = new QTreeView;
    m_assetsView->setModel(m_fsModel);
    m_assetsView->setDragEnabled(true);
    m_assetsView->setDragDropMode(QAbstractItemView::DragOnly);
    m_assetsView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_assetsView->setHeaderHidden(true);
    m_assetsView->setIconSize(QSize(20, 20));
    m_assetsView->setEditTriggers(QAbstractItemView::EditKeyPressed);   // F2 改名；雙擊 = 開啟
    for (int c = 1; c < 4; ++c)
        m_assetsView->hideColumn(c);
    connect(m_assetsView, &QTreeView::activated, this, &MainWindow::onAssetActivated);
    connect(m_assetsView, &QWidget::customContextMenuRequested, this, &MainWindow::assetContextMenu);
    auto* projDock = new QDockWidget("Project", this);
    projDock->setObjectName("ProjectDock");
    projDock->setWidget(m_assetsView);
    addDockWidget(Qt::BottomDockWidgetArea, projDock);

    // ---- 下：Console（雙擊錯誤訊息可以跳到腳本那一行）
    auto* consoleBox = new QWidget;
    auto* col = new QVBoxLayout(consoleBox);
    col->setContentsMargins(0, 0, 0, 0);
    auto* bar = new QHBoxLayout;
    auto* clearBtn = new QPushButton("Clear");
    m_clearOnPlay = new QCheckBox("Clear on Play");
    m_clearOnPlay->setChecked(true);
    bar->addWidget(clearBtn);
    bar->addWidget(m_clearOnPlay);
    auto* hint = new QLabel("（雙擊錯誤訊息可跳到腳本）");
    hint->setStyleSheet("color:#777;");
    bar->addWidget(hint);
    bar->addStretch();
    col->addLayout(bar);
    m_console = new QPlainTextEdit;
    m_console->setReadOnly(true);
    m_console->setMaximumBlockCount(3000);
    m_console->viewport()->installEventFilter(this);
    col->addWidget(m_console);
    connect(clearBtn, &QPushButton::clicked, m_console, &QPlainTextEdit::clear);
    auto* consoleDock = new QDockWidget("Console", this);
    consoleDock->setObjectName("ConsoleDock");
    consoleDock->setWidget(consoleBox);
    addDockWidget(Qt::BottomDockWidgetArea, consoleDock);
    tabifyDockWidget(projDock, consoleDock);

    // ---- 下：Tile Palette、Profiler
    m_tilePalette = new TilePalette(this);
    m_sceneView->setTilePalette(m_tilePalette);
    m_tileDock = new QDockWidget("Tile Palette", this);
    m_tileDock->setObjectName("TilePaletteDock");
    m_tileDock->setWidget(m_tilePalette);
    addDockWidget(Qt::BottomDockWidgetArea, m_tileDock);
    tabifyDockWidget(consoleDock, m_tileDock);
    connect(m_sceneView, &SceneView::toolChanged, this, [this] { m_tilePalette->setMode(TilePalette::Off); });

    m_profiler = new ProfilerPanel;
    m_profilerDock = new QDockWidget("Profiler", this);
    m_profilerDock->setObjectName("ProfilerDock");
    m_profilerDock->setWidget(m_profiler);
    addDockWidget(Qt::BottomDockWidgetArea, m_profilerDock);
    tabifyDockWidget(m_tileDock, m_profilerDock);
    projDock->raise();

    connect(&m_scriptWatcher, &QFileSystemWatcher::fileChanged, this, &MainWindow::onScriptFileChanged);

    statusBar()->showMessage("歡迎使用 QtMiniEngine");
}

void MainWindow::buildMenus()
{
    // ------------------------------------------------ File
    QMenu* file = menuBar()->addMenu("&File");
    file->addAction("Project Hub…", this, [this] {
        if (isPlaying())
            stop();
        if (maybeSaveScene() && maybeSaveScripts())
            showHub();
    });
    file->addSeparator();
    file->addAction("New Scene…", this, &MainWindow::newScene);
    QMenu* sceneMenu = file->addMenu("Open Scene");
    connect(sceneMenu, &QMenu::aboutToShow, this, [this, sceneMenu] {
        sceneMenu->clear();
        for (const QString& s : m_project.scenes())
            sceneMenu->addAction(s, this, [this, s] { openScene(s); });
    });
    QAction* save = file->addAction("Save", this, [this] {
        if (auto* ed = qobject_cast<ScriptEditor*>(m_tabs->currentWidget())) {
            ed->save();
            statusBar()->showMessage("已儲存 " + QFileInfo(ed->path()).fileName(), 3000);
            refresh(RefreshInspector);
        } else {
            saveScene();
        }
    });
    save->setShortcut(QKeySequence::Save);
    file->addAction("Save Scene As…", this, &MainWindow::saveSceneAs);
    file->addSeparator();
    QAction* settings = file->addAction("Project Settings…", this, &MainWindow::showProjectSettings);
    settings->setShortcut(QKeySequence("Ctrl+,"));
    QAction* buildSettings = file->addAction("Build Settings…", this, [this] { showBuildDialog(false); });
    buildSettings->setShortcut(QKeySequence("Ctrl+Shift+B"));
    QAction* build = file->addAction("Build", this, [this] { doBuild(false); });
    build->setShortcut(QKeySequence("Ctrl+B"));
    QAction* buildRun = file->addAction("Build And Run", this, [this] { doBuild(true); });
    buildRun->setShortcut(QKeySequence("Ctrl+Alt+B"));
    file->addSeparator();
    QAction* quit = file->addAction("Quit", this, &QWidget::close);
    quit->setShortcut(QKeySequence::Quit);

    // ------------------------------------------------ Edit
    QMenu* edit = menuBar()->addMenu("&Edit");
    QAction* undo = m_undo->createUndoAction(this, "Undo");
    undo->setShortcut(QKeySequence::Undo);
    QAction* redo = m_undo->createRedoAction(this, "Redo");
    redo->setShortcuts({QKeySequence::Redo, QKeySequence("Ctrl+Y")});
    edit->addAction(undo);
    edit->addAction(redo);
    edit->addSeparator();
    QAction* copy = edit->addAction("Copy", this, &MainWindow::copySelected);
    copy->setShortcut(QKeySequence::Copy);
    QAction* pasteAct = edit->addAction("Paste", this, &MainWindow::paste);
    pasteAct->setShortcut(QKeySequence::Paste);
    QAction* dup = edit->addAction("Duplicate", this, &MainWindow::duplicateSelected);
    dup->setShortcut(QKeySequence("Ctrl+D"));
    QAction* del = edit->addAction("Delete", this, &MainWindow::deleteSelected);
    del->setShortcuts({QKeySequence::Delete, QKeySequence(Qt::Key_Backspace)});
    QAction* rename = edit->addAction("Rename", this, [this] { m_hierarchy->editName(m_selected); });
    rename->setShortcut(QKeySequence(Qt::Key_F2));
    edit->addSeparator();
    QAction* frame = edit->addAction("Frame Selected", this, [this] { m_sceneView->frameSelected(); });
    frame->setShortcut(QKeySequence(Qt::Key_F));
    frame->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    m_sceneView->addAction(frame);
    edit->addAction("Reset Scene Camera", this, [this] { m_sceneView->resetCamera(); });
    m_editActions = {undo, redo, pasteAct, dup, del};

    // ------------------------------------------------ GameObject
    QMenu* goMenu = menuBar()->addMenu("&GameObject");
    auto addPreset = [this](QMenu* m, const QString& label, const QString& kind, const QKeySequence& ks = {}) {
        QAction* a = m->addAction(label, this, [this, kind] { createPreset(kind); });
        if (!ks.isEmpty())
            a->setShortcut(ks);
        m_editActions << a;
    };
    addPreset(goMenu, "Create Empty", "Empty", QKeySequence("Ctrl+Shift+N"));
    m_editActions << goMenu->addAction("Create Empty Child", this, [this] { createPreset("Empty", selectedObject()); });
    QMenu* obj2d = goMenu->addMenu("2D Object");
    addPreset(obj2d, "Square", "Square");
    addPreset(obj2d, "Circle", "Circle");
    addPreset(obj2d, "Triangle", "Triangle");
    addPreset(obj2d, "Sprite (圖片)…", "ImageSprite");
    addPreset(obj2d, "Tilemap", "Tilemap");
    QMenu* phys = goMenu->addMenu("Physics");
    addPreset(phys, "Platform（靜態地板）", "Platform");
    addPreset(phys, "Physics Box（會掉落）", "PhysicsBox");
    addPreset(phys, "Physics Ball（會滾會彈）", "PhysicsBall");
    addPreset(phys, "Trigger Zone", "Trigger");
    QMenu* fx = goMenu->addMenu("Effects");
    addPreset(fx, "Particle System", "Particles");
    addPreset(fx, "Audio Source", "Audio");
    addPreset(fx, "Light 2D", "Light");
    QMenu* ui = goMenu->addMenu("UI");
    addPreset(ui, "Button", "UIButton");
    addPreset(ui, "Text", "UIText");
    addPreset(ui, "Image / Panel", "UIImage");
    addPreset(goMenu, "World Text", "Text");
    addPreset(goMenu, "Camera", "Camera");

    // ------------------------------------------------ View
    QMenu* viewMenu = menuBar()->addMenu("&View");
    auto toggle = [this, viewMenu](const QString& label, bool on, const std::function<void(bool)>& fn) {
        QAction* a = viewMenu->addAction(label);
        a->setCheckable(true);
        a->setChecked(on);
        connect(a, &QAction::toggled, this, fn);
        return a;
    };
    toggle("Scene: Grid", true, [this](bool on) { m_sceneView->showGrid = on; m_sceneView->update(); });
    toggle("Scene: Colliders", false, [this](bool on) { m_sceneView->showColliders = on; m_sceneView->update(); });
    toggle("Scene: Lighting Preview", false, [this](bool on) { m_sceneView->showLighting = on; m_sceneView->update(); });
    toggle("Game: Colliders", false, [this](bool on) { m_gameView->showColliders = on; m_gameView->update(); });
    toggle("Game: Stats Overlay", true, [this](bool on) { m_gameView->showStats = on; m_gameView->update(); });
    viewMenu->addSeparator();
    viewMenu->addAction(m_tileDock->toggleViewAction());
    viewMenu->addAction(m_profilerDock->toggleViewAction());
    for (QDockWidget* d : findChildren<QDockWidget*>())
        if (d != m_tileDock && d != m_profilerDock)
            viewMenu->addAction(d->toggleViewAction());

    // ------------------------------------------------ Help
    QMenu* help = menuBar()->addMenu("&Help");
    help->addAction("Script API…", this, &MainWindow::showApiHelp);
    help->addAction("About", this, [this] {
        QMessageBox::about(this, "QtMiniEngine",
                           "<h3>QtMiniEngine 1.2</h3><p>A 2D game engine written in C++17 with Qt 6.</p>"
                           "<p>Scene editor, component system, prefabs, JavaScript scripting, 2D physics, "
                           "sprite animation, particles, tilemaps, 2D lighting, collision layers, tweens, "
                           "hot reload, a frame profiler, audio, UI, and standalone builds.</p>");
    });

    // ------------------------------------------------ Toolbar
    QToolBar* tb = addToolBar("Main");
    tb->setObjectName("MainToolbar");
    tb->setMovable(false);
    auto* tools = new QActionGroup(this);
    const struct {
        const char* label;
        const char* key;
        SceneView::Tool tool;
    } toolDefs[] = {{"✥ Move", "W", SceneView::MoveTool}, {"⟳ Rotate", "E", SceneView::RotateTool},
                    {"⤢ Scale", "R", SceneView::ScaleTool}};
    for (const auto& t : toolDefs) {
        QAction* a = tb->addAction(t.label);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(t.key));
        a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        a->setToolTip(QString("%1 (%2)").arg(t.label, t.key));
        m_sceneView->addAction(a);
        tools->addAction(a);
        SceneView::Tool tool = t.tool;
        connect(a, &QAction::triggered, this, [this, tool] { m_sceneView->setTool(tool); });
        if (tool == SceneView::MoveTool)
            a->setChecked(true);
        connect(m_sceneView, &SceneView::toolChanged, a, [a, tool](int cur) { a->setChecked(cur == tool); });
    }
    m_snapAct = tb->addAction("# Snap");
    m_snapAct->setCheckable(true);
    m_snapAct->setToolTip("格點吸附（移動 10、旋轉 15°、縮放 0.1）；拖曳時按住 Ctrl 也可暫時吸附");

    auto* spacerL = new QWidget;
    spacerL->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacerL);
    m_playAct = tb->addAction("▶  Play", this, &MainWindow::play);
    m_playAct->setCheckable(true);
    m_playAct->setShortcut(QKeySequence("Ctrl+P"));
    m_playAct->setToolTip("Play / Stop (Ctrl+P)");
    m_pauseAct = tb->addAction("❚❚ Pause", this, &MainWindow::togglePause);
    m_pauseAct->setCheckable(true);
    m_pauseAct->setShortcut(QKeySequence("Ctrl+Shift+P"));
    m_pauseAct->setEnabled(false);
    m_stepAct = tb->addAction("▶| Step", this, [this] {
        if (m_runtime) {
            m_runtime->setPaused(true);
            m_pauseAct->setChecked(true);
            m_runtime->stepFrame();
        }
    });
    m_stepAct->setEnabled(false);
    auto* spacerR = new QWidget;
    spacerR->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacerR);
    tb->addAction("⚙ Settings", this, &MainWindow::showProjectSettings);
    tb->addAction("📦 Build", this, [this] { showBuildDialog(false); });
    tb->addAction("🚀 Build & Run", this, [this] { showBuildDialog(true); });
}

void MainWindow::applyDefaultLayout()
{
    QDockWidget *hier = nullptr, *insp = nullptr, *proj = nullptr;
    for (QDockWidget* d : findChildren<QDockWidget*>()) {
        if (d->objectName() == "HierarchyDock") hier = d;
        if (d->objectName() == "InspectorDock") insp = d;
        if (d->objectName() == "ProjectDock") proj = d;
    }
    if (hier && insp)
        resizeDocks({hier, insp}, {250, 340}, Qt::Horizontal);
    if (proj)
        resizeDocks({proj}, {200}, Qt::Vertical);
}

void MainWindow::connectLog()
{
    connect(Log::instance(), &Log::message, this, [this](int level, const QString& text) {
        static const char* colors[] = {"#d4d4d4", "#e5c07b", "#f07070"};
        static const char* icons[] = {"ℹ", "⚠", "✖"};
        m_console->appendHtml(QString("<span style='color:%1'>%2 %3</span>")
                                  .arg(colors[level], icons[level], text.toHtmlEscaped()));
        if (level == Log::Error)
            statusBar()->showMessage("✖ " + text, 6000);
    });
}

// Console：雙擊「scripts/Player.js:34」這種訊息就跳到腳本那一行
bool MainWindow::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == m_console->viewport() && e->type() == QEvent::MouseButtonDblClick) {
        auto* me = static_cast<QMouseEvent*>(e);
        QString line = m_console->cursorForPosition(me->position().toPoint()).block().text();
        static const QRegularExpression re(R"(([\w\-./]+\.js):(\d+))");
        auto m = re.match(line);
        if (m.hasMatch() && !m_project.root.isEmpty()) {
            openScript(m_project.assetAbs(m.captured(1)), m.captured(2).toInt());
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, e);
}

// ================================================================== 專案 / 場景
bool MainWindow::showHub()
{
    hide();
    ProjectHub hub;
    if (hub.exec() == QDialog::Accepted && openProject(hub.selectedProject())) {
        show();
        return true;
    }
    if (!m_project.root.isEmpty()) {   // 取消 → 回到原本的專案
        show();
        return true;
    }
    return false;
}

bool MainWindow::openProject(const QString& dir)
{
    if (isPlaying())
        stop();
    Project p;
    if (!p.load(dir)) {
        QMessageBox::warning(this, "開啟專案", "這個資料夾不是 QtMiniEngine 專案（找不到 project.json）：\n" + dir);
        return false;
    }
    // 關掉舊專案的腳本分頁
    for (int i = m_tabs->count() - 1; i >= 2; --i) {
        QWidget* w = m_tabs->widget(i);
        m_tabs->removeTab(i);
        w->deleteLater();
    }
    m_project = p;
    Project::setCurrent(&m_project);
    Assets::clearCache();
    Prefab::clearCache();
    ProjectHub::addRecent(m_project.root);

    m_fsModel->setRootPath(m_project.root);
    m_assetsView->setRootIndex(m_fsModel->index(m_project.root));

    QStringList scenes = m_project.scenes();
    QString start = scenes.contains(m_project.startScene) ? m_project.startScene
                                                          : (scenes.isEmpty() ? QString() : scenes.first());
    m_scene.clear();
    m_sceneName = "Main";
    if (!start.isEmpty()) {
        m_scene.load(m_project.scenePath(start));
        m_sceneName = start;
    }
    m_undo->clear();
    m_selected = 0;
    m_sceneView->resetCamera();
    refresh(RefreshAll);
    updateTitle();
    Log::info("開啟專案：" + m_project.root);
    return true;
}

void MainWindow::openScene(const QString& name)
{
    if (isPlaying())
        stop();
    if (!maybeSaveScene())
        return;
    Scene tmp;
    if (!tmp.load(m_project.scenePath(name)))
        return;
    m_scene.fromJson(tmp.toJson());
    m_sceneName = name;
    m_undo->clear();
    m_selected = 0;
    refresh(RefreshAll);
    updateTitle();
    Log::info("開啟場景：" + name);
}

bool MainWindow::maybeSaveScene()
{
    if (m_undo->isClean() || m_project.root.isEmpty())
        return true;
    auto r = QMessageBox::question(this, "儲存場景", QString("場景「%1」已修改，要儲存嗎？").arg(m_sceneName),
                                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel)
        return false;
    if (r == QMessageBox::Save)
        return saveScene();
    return true;
}

bool MainWindow::maybeSaveScripts()
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        auto* ed = qobject_cast<ScriptEditor*>(m_tabs->widget(i));
        if (ed && ed->document()->isModified()) {
            auto r = QMessageBox::question(this, "儲存腳本", QFileInfo(ed->path()).fileName() + " 已修改，要儲存嗎？",
                                           QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
            if (r == QMessageBox::Cancel)
                return false;
            if (r == QMessageBox::Save)
                ed->save();
        }
    }
    return true;
}

bool MainWindow::saveScene()
{
    if (m_project.root.isEmpty())
        return false;
    m_scene.name = m_sceneName;
    if (!m_scene.save(m_project.scenePath(m_sceneName)))
        return false;
    m_undo->setClean();
    statusBar()->showMessage("已儲存場景 " + m_sceneName, 3000);
    updateTitle();
    return true;
}

void MainWindow::saveSceneAs()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "Save Scene As", "場景名稱：", QLineEdit::Normal, m_sceneName, &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    m_sceneName = name;
    saveScene();
}

void MainWindow::newScene()
{
    if (isPlaying())
        stop();
    if (!maybeSaveScene())
        return;
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Scene", "場景名稱：", QLineEdit::Normal, "Level2", &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    if (QFileInfo::exists(m_project.scenePath(name))) {
        QMessageBox::warning(this, "New Scene", "已經有同名場景了");
        return;
    }
    m_scene.clear();
    m_scene.name = name;
    GameObject* cam = m_scene.createObject("Main Camera");
    cam->addComponent("Camera");
    m_sceneName = name;
    saveScene();
    m_undo->clear();
    m_selected = 0;
    refresh(RefreshAll);
}

void MainWindow::showProjectSettings()
{
    if (m_project.root.isEmpty())
        return;
    ProjectSettingsDialog dlg(&m_project, this);
    if (dlg.exec() == QDialog::Accepted) {
        dlg.apply();
        updateTitle();
        m_sceneView->update();
        refresh(RefreshInspector);
    }
}

void MainWindow::updateTitle()
{
    QString t = "QtMiniEngine";
    if (!m_project.root.isEmpty())
        t += " — " + m_project.name + " — " + m_sceneName + (m_undo->isClean() ? "" : " *");
    if (isPlaying())
        t += "  [Playing]";
    setWindowTitle(t);
}

// ================================================================== 修改與刷新
void MainWindow::select(quint64 id)
{
    if (id && !scene()->findById(id))
        id = 0;
    if (id == m_selected)
        return;
    m_selected = id;
    m_hierarchy->setSelected(id);
    GameObject* go = selectedObject();
    m_tilePalette->setTarget(go);
    if (go && go->get<Tilemap>() && !m_tileDock->isVisible())
        m_tileDock->show();
    if (go && go->get<Tilemap>())
        m_tileDock->raise();
    refresh(RefreshInspector | RefreshViews);
}

bool MainWindow::snapEnabled() const { return m_snapAct && m_snapAct->isChecked(); }

void MainWindow::modify(const QString& text, const std::function<void()>& fn, const QString& mergeTag, int flags)
{
    if (isPlaying()) {   // Play 模式：直接改執行中的場景，不進 Undo
        fn();
        refresh(flags);
        return;
    }
    QJsonObject before = m_scene.toJson();
    fn();
    QJsonObject after = m_scene.toJson();
    if (before == after) {
        refresh(flags);
        return;
    }
    m_undo->push(new SnapshotCommand(this, text, before, after, mergeTag));
    refresh(flags);
}

void MainWindow::beginInteractive()
{
    if (isPlaying())
        return;
    m_interactiveBefore = m_scene.toJson();
    m_interactive = true;
}

void MainWindow::endInteractive(const QString& text)
{
    if (isPlaying()) {
        refresh(RefreshValues | RefreshViews);
        return;
    }
    if (!m_interactive)
        return;
    m_interactive = false;
    QJsonObject after = m_scene.toJson();
    if (after != m_interactiveBefore)
        m_undo->push(new SnapshotCommand(this, text, m_interactiveBefore, after, {}));
    refresh(RefreshValues | RefreshViews);
}

void MainWindow::restoreScene(const QJsonObject& json)
{
    m_scene.fromJson(json);
    if (!m_scene.findById(m_selected))
        m_selected = 0;
    refresh(RefreshAll);
}

// Hierarchy / Inspector 的重建延後到事件迴圈下一輪，避免在元件自己的 signal 裡把自己刪掉
void MainWindow::refresh(int flags)
{
    if (flags & RefreshViews)
        m_sceneView->update();
    int deferred = flags & (RefreshHierarchy | RefreshInspector | RefreshValues);
    if (!deferred)
        return;
    bool scheduled = m_pendingRefresh != 0;
    m_pendingRefresh |= deferred;
    if (!scheduled)
        QTimer::singleShot(0, this, &MainWindow::flushRefresh);
}

void MainWindow::flushRefresh()
{
    int f = m_pendingRefresh;
    m_pendingRefresh = 0;
    if (f & RefreshHierarchy) {
        m_hierarchy->rebuild(scene(), m_selected);
        m_liveSignature = HierarchyPanel::signature(scene());
    }
    if (f & RefreshInspector)
        m_inspector->rebuild(selectedObject());
    else if (f & RefreshValues)
        m_inspector->refreshValues();
    if (f & (RefreshInspector | RefreshValues))
        m_tilePalette->setTarget(selectedObject());   // tileset 可能改了
    m_sceneView->update();
}

void MainWindow::showTilePalette(bool startPainting)
{
    m_tileDock->show();
    m_tileDock->raise();
    m_tilePalette->setTarget(selectedObject());
    if (startPainting)
        m_tilePalette->setMode(TilePalette::Paint);
    m_tabs->setCurrentWidget(m_sceneView);
    m_sceneView->setFocus();
}

// ------------------------------------------------------------------ 腳本熱重載
void MainWindow::watchScripts()
{
    if (!m_scriptWatcher.files().isEmpty())
        m_scriptWatcher.removePaths(m_scriptWatcher.files());
    QStringList files;
    for (const QString& rel : m_project.assets("script"))
        files << m_project.assetAbs(rel);
    if (!files.isEmpty())
        m_scriptWatcher.addPaths(files);
}

void MainWindow::onScriptFileChanged(const QString& absPath)
{
    if (!m_runtime)
        return;
    // 有些編輯器存檔是「刪掉再寫入」，watcher 會失去這個檔案 → 重新加入
    if (QFileInfo::exists(absPath) && !m_scriptWatcher.files().contains(absPath))
        m_scriptWatcher.addPath(absPath);
    QString rel = m_project.assetRel(absPath);
    if (rel.isEmpty())
        return;
    bool scheduled = !m_pendingReloads.isEmpty();
    m_pendingReloads.insert(rel);
    if (scheduled)
        return;
    QTimer::singleShot(150, this, [this] {   // 合併短時間內的多次變更
        QSet<QString> list = std::exchange(m_pendingReloads, {});
        if (!m_runtime)
            return;
        for (const QString& r : list) {
            int n = m_runtime->reloadScript(r);
            if (n > 0)
                statusBar()->showMessage(QString("熱重載 %1（%2 個實例）").arg(r).arg(n), 4000);
        }
    });
}

// Play 模式：同步 Hierarchy（結構變了才重建）與 Inspector 數值
void MainWindow::liveTick()
{
    if (!m_runtime)
        return;
    QString sig = HierarchyPanel::signature(scene());
    if (sig != m_liveSignature) {
        m_liveSignature = sig;
        m_hierarchy->rebuild(scene(), m_selected);
    }
    if (m_selected && !scene()->findById(m_selected)) {   // 選取的物件被刪掉了
        m_selected = 0;
        m_inspector->rebuild(nullptr);
    } else if (m_inspector->shownId() != m_selected) {
        m_inspector->rebuild(selectedObject());
    } else {
        m_inspector->refreshValues();
    }
}

// ================================================================== 建立物件
GameObject* MainWindow::createPreset(const QString& kind, GameObject* parent)
{
    if (isPlaying() || m_project.root.isEmpty())
        return nullptr;
    if (kind == "ImageSprite") {
        QString file = QFileDialog::getOpenFileName(this, "選擇圖片", m_project.assetsDir(),
                                                    "Images (*.png *.jpg *.jpeg *.bmp *.gif)");
        if (file.isEmpty())
            return nullptr;
        QString image = m_project.assetRel(file);
        if (image.isEmpty()) {   // 不在 assets 內 → 複製進來
            QDir().mkpath(m_project.assetsDir() + "/sprites");
            QString dest = m_project.assetsDir() + "/sprites/" + QFileInfo(file).fileName();
            QFile::copy(file, dest);
            image = m_project.assetRel(dest);
        }
        return createSpriteFromImage(image, m_sceneView->viewCenter());
    }

    GameObject* created = nullptr;
    QPointF pos = parent ? QPointF() : m_sceneView->viewCenter();
    pos = QPointF(std::round(pos.x() / 10) * 10, std::round(pos.y() / 10) * 10);
    modify("Create " + kind, [&] {
        static const QHash<QString, QString> names = {
            {"Empty", "GameObject"}, {"Square", "Square"}, {"Circle", "Circle"}, {"Triangle", "Triangle"},
            {"Platform", "Platform"}, {"PhysicsBox", "Box"}, {"PhysicsBall", "Ball"}, {"Trigger", "Trigger"},
            {"Text", "Text"}, {"UIText", "UI Text"}, {"UIButton", "Button"}, {"UIImage", "UI Panel"},
            {"Particles", "Particle System"}, {"Audio", "Audio Source"}, {"Camera", "Camera"},
            {"Tilemap", "Tilemap"}, {"Light", "Light 2D"}};
        GameObject* go = m_scene.createObject(names.value(kind, kind), parent);
        go->transform()->position = pos;
        auto sprite = [go](int shape, QColor color, QPointF size) {
            auto* sr = static_cast<SpriteRenderer*>(go->addComponent("SpriteRenderer"));
            sr->shape = shape;
            sr->color = color;
            sr->size = size;
            return sr;
        };
        if (kind == "Square")
            sprite(SpriteRenderer::Rectangle, QColor(240, 240, 240), {100, 100});
        else if (kind == "Circle")
            sprite(SpriteRenderer::Ellipse, QColor(240, 240, 240), {100, 100});
        else if (kind == "Triangle")
            sprite(SpriteRenderer::Triangle, QColor(240, 240, 240), {100, 100});
        else if (kind == "Platform") {
            sprite(SpriteRenderer::Rectangle, QColor(120, 85, 60), {400, 40});
            go->addComponent("BoxCollider2D")->onAddedInEditor();
            go->tag = "Ground";
        } else if (kind == "PhysicsBox") {
            sprite(SpriteRenderer::Rectangle, QColor(230, 160, 70), {60, 60});
            go->addComponent("Rigidbody2D");
            go->addComponent("BoxCollider2D")->onAddedInEditor();
        } else if (kind == "PhysicsBall") {
            sprite(SpriteRenderer::Ellipse, QColor(90, 180, 240), {60, 60});
            auto* rb = static_cast<Rigidbody2D*>(go->addComponent("Rigidbody2D"));
            rb->bounciness = 0.6;
            go->addComponent("CircleCollider2D")->onAddedInEditor();
        } else if (kind == "Trigger") {
            auto* col = static_cast<BoxCollider2D*>(go->addComponent("BoxCollider2D"));
            col->isTrigger = true;
            col->size = QPointF(150, 150);
        } else if (kind == "Text") {
            go->addComponent("TextRenderer");
        } else if (kind == "UIText") {
            auto* tr = static_cast<TextRenderer*>(go->addComponent("TextRenderer"));
            tr->screenSpace = true;
            tr->alignment = TextRenderer::Left;
            tr->fontSize = 28;
            tr->text = "UI Text";
            go->transform()->position = QPointF(20, 20);
        } else if (kind == "UIButton") {
            go->addComponent("UIButton");
            go->transform()->position = QPointF(m_project.width / 2.0 - 110, m_project.height / 2.0 - 30);
        } else if (kind == "UIImage") {
            auto* sr = sprite(SpriteRenderer::Rectangle, QColor(0, 0, 0, 140), {300, 160});
            sr->screenSpace = true;
            sr->sortingOrder = 150;
            go->transform()->position = QPointF(20, 60);
        } else if (kind == "Tilemap") {
            auto* tm = static_cast<Tilemap*>(go->addComponent("Tilemap"));
            tm->collision = true;
            go->tag = "Ground";
            go->transform()->position = QPointF();
            QStringList images = m_project.assets("image");   // 優先挑檔名像 tileset 的圖片
            for (const QString& img : images)
                if (img.contains("tile", Qt::CaseInsensitive)) { tm->tileset = img; break; }
        } else if (kind == "Light") {
            go->addComponent("Light2D");
            for (GameObject* o : m_scene.allInOrder()) {   // 燈光需要主攝影機開啟 lighting
                Camera* cam = o->get<Camera>();
                if (!cam || !cam->enabled || !o->activeInHierarchy())
                    continue;
                if (!cam->lighting) {
                    cam->lighting = true;
                    Log::info("已在主攝影機開啟 lighting（燈光效果需要這個選項）");
                }
                break;
            }
        } else if (kind == "Particles") {
            go->addComponent("ParticleSystem");
        } else if (kind == "Audio") {
            go->addComponent("AudioSource");
        } else if (kind == "Camera") {
            go->addComponent("Camera");
        }
        created = go;
    });
    if (created) {
        select(created->id);
        refresh(RefreshHierarchy);
    }
    return created;
}

GameObject* MainWindow::createSpriteFromImage(const QString& relPath, const QPointF& worldPos)
{
    if (isPlaying())
        return nullptr;
    GameObject* created = nullptr;
    QPixmap pm = Assets::image(relPath);
    modify("Create Sprite", [&] {
        GameObject* go = m_scene.createObject(QFileInfo(relPath).completeBaseName());
        go->transform()->position = worldPos;
        auto* sr = static_cast<SpriteRenderer*>(go->addComponent("SpriteRenderer"));
        sr->image = relPath;
        if (!pm.isNull())
            sr->size = QPointF(pm.width(), pm.height());
        created = go;
    });
    if (created)
        select(created->id);
    return created;
}

GameObject* MainWindow::instantiatePrefab(const QString& relPath, const QPointF& worldPos)
{
    if (isPlaying())
        return nullptr;
    GameObject* created = nullptr;
    modify("Instantiate Prefab", [&] {
        created = Prefab::instantiate(&m_scene, relPath);
        if (created)
            created->setWorldPosition(worldPos);
    });
    if (created)
        select(created->id);
    return created;
}

void MainWindow::addScriptTo(GameObject* go, const QString& relPath)
{
    if (!go || isPlaying())
        return;
    quint64 id = go->id;
    modify("Add Script", [this, id, relPath] {
        GameObject* g = m_scene.findById(id);
        if (!g) return;
        auto* sc = static_cast<ScriptComponent*>(g->addComponent("Script"));
        if (sc) sc->script = relPath;
    });
    select(id);
    refresh(RefreshInspector);
}

void MainWindow::addAudioTo(GameObject* go, const QString& relPath)
{
    if (!go || isPlaying())
        return;
    quint64 id = go->id;
    modify("Add AudioSource", [this, id, relPath] {
        GameObject* g = m_scene.findById(id);
        if (!g) return;
        auto* as = g->get<AudioSource>();
        if (!as) as = static_cast<AudioSource*>(g->addComponent("AudioSource"));
        if (as) as->clip = relPath;
    });
    select(id);
    refresh(RefreshInspector);
}

QString MainWindow::newScriptAsset(const QString& suggested)
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Script", "腳本名稱（英文）：", QLineEdit::Normal,
                                         suggested.isEmpty() ? "NewBehaviour" : suggested, &ok).trimmed();
    if (!ok || name.isEmpty())
        return QString();
    name.remove(QRegularExpression("[^A-Za-z0-9_]"));
    if (name.isEmpty())
        name = "NewBehaviour";
    QDir().mkpath(m_project.assetsDir() + "/scripts");
    QString path = m_project.assetsDir() + "/scripts/" + name + ".js";
    if (QFileInfo::exists(path)) {
        QMessageBox::information(this, "New Script", "已經有 " + name + ".js，直接使用它。");
        return m_project.assetRel(path);
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QString();
    f.write(QString(kScriptTemplate).arg(name).toUtf8());
    f.close();
    Log::info("建立腳本 " + path);
    return m_project.assetRel(path);
}

void MainWindow::openScript(const QString& absPath, int line)
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (auto* ed = qobject_cast<ScriptEditor*>(m_tabs->widget(i)); ed && ed->path() == absPath) {
            m_tabs->setCurrentIndex(i);
            if (line > 0)
                ed->gotoLine(line);
            return;
        }
    }
    auto* ed = new ScriptEditor;
    if (!ed->load(absPath)) {
        delete ed;
        Log::error("無法開啟 " + absPath);
        return;
    }
    QString title = "📝 " + QFileInfo(absPath).fileName();
    int idx = m_tabs->addTab(ed, title);
    m_tabs->setCurrentIndex(idx);
    if (line > 0)
        ed->gotoLine(line);
    connect(ed->document(), &QTextDocument::modificationChanged, this, [this, ed, title](bool modified) {
        int i = m_tabs->indexOf(ed);
        if (i >= 0)
            m_tabs->setTabText(i, title + (modified ? " *" : ""));
    });
}

void MainWindow::saveAllScripts()
{
    for (int i = 0; i < m_tabs->count(); ++i)
        if (auto* ed = qobject_cast<ScriptEditor*>(m_tabs->widget(i)); ed && ed->document()->isModified())
            ed->save();
}

void MainWindow::deleteSelected()
{
    GameObject* go = selectedObject();
    if (!go || isPlaying())
        return;
    modify("Delete " + go->name, [this, go] { m_scene.destroyObject(go); });
    m_selected = 0;
    refresh(RefreshAll);
}

void MainWindow::duplicateSelected()
{
    GameObject* go = selectedObject();
    if (!go || isPlaying())
        return;
    GameObject* clone = nullptr;
    modify("Duplicate " + go->name, [&] { clone = m_scene.duplicate(go); });
    if (clone)
        select(clone->id);
    refresh(RefreshHierarchy);
}

void MainWindow::copySelected()
{
    GameObject* go = selectedObject();
    if (!go)
        return;
    QJsonObject o;
    o[kClipboardKey] = go->toJson();
    QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    statusBar()->showMessage("已複製 " + go->name + "（可以貼到其他場景）", 3000);
}

void MainWindow::paste()
{
    if (isPlaying())
        return;
    QJsonObject o = QJsonDocument::fromJson(QApplication::clipboard()->text().toUtf8()).object();
    if (!o.contains(kClipboardKey))
        return;
    GameObject* sel = selectedObject();
    GameObject* parent = sel ? sel->parent : nullptr;
    int index = sel ? m_scene.siblingsOf(sel).indexOf(sel) + 1 : -1;
    GameObject* pasted = nullptr;
    modify("Paste", [&] { pasted = m_scene.instantiateFromJson(o.value(kClipboardKey).toObject(), parent, false, index); });
    if (pasted)
        select(pasted->id);
    refresh(RefreshHierarchy);
}

// ================================================================== Prefab
void MainWindow::createPrefabFrom(quint64 id)
{
    GameObject* go = m_scene.findById(id);
    if (!go || isPlaying())
        return;
    bool ok = false;
    QString name = QInputDialog::getText(this, "存成 Prefab", "Prefab 名稱：", QLineEdit::Normal, go->name, &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    name.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    QString rel = "prefabs/" + name + ".prefab";
    if (QFileInfo::exists(m_project.assetAbs(rel)) &&
        QMessageBox::question(this, "存成 Prefab", rel + " 已經存在，要覆蓋嗎？") != QMessageBox::Yes)
        return;
    modify("Create Prefab", [&] { Prefab::save(rel, go); });
    Log::info("建立 Prefab：" + rel + "（拖到場景或用 Scene.instantiate(\"" + rel + "\", x, y) 產生）");
}

// 用 prefab 內容取代 go（保留位置 / 旋轉 / 縮放 / 父物件 / 順序 / 根物件 id）
void MainWindow::replaceWithPrefab(GameObject* go, const QString& relPath)
{
    QJsonObject json = Prefab::load(relPath);
    if (json.isEmpty())
        return;
    QJsonArray comps = json.value("components").toArray();
    if (!comps.isEmpty()) {
        QJsonObject t = comps[0].toObject();
        Transform* tr = go->transform();
        t["position"] = QJsonArray{tr->position.x(), tr->position.y()};
        t["rotation"] = tr->rotation;
        t["scale"] = QJsonArray{tr->scale.x(), tr->scale.y()};
        comps[0] = t;
        json["components"] = comps;
    }
    json["id"] = double(go->id);
    json["name"] = go->name;
    GameObject* parent = go->parent;
    int index = m_scene.siblingsOf(go).indexOf(go);
    m_scene.destroyObject(go);
    GameObject* fresh = m_scene.instantiateFromJson(json, parent, true, index);
    fresh->prefab = relPath;
}

void MainWindow::applyPrefab(quint64 id)
{
    GameObject* go = m_scene.findById(id);
    if (!go || go->prefab.isEmpty())
        return;
    QString rel = go->prefab;
    int updated = 0;
    modify("Apply Prefab", [&] {
        Prefab::save(rel, go);
        QList<quint64> ids;   // 先記下 id，因為取代時會刪除物件
        for (GameObject* other : m_scene.allInOrder())
            if (other != go && other->prefab == rel && !Scene::isAncestor(go, other))
                ids << other->id;
        for (quint64 oid : ids) {
            if (GameObject* other = m_scene.findById(oid)) {
                replaceWithPrefab(other, rel);
                ++updated;
            }
        }
    });
    statusBar()->showMessage(QString("已更新 Prefab %1（同步了 %2 個實例）").arg(rel).arg(updated), 4000);
}

void MainWindow::revertPrefab(quint64 id)
{
    GameObject* go = m_scene.findById(id);
    if (!go || go->prefab.isEmpty())
        return;
    QString rel = go->prefab;
    modify("Revert Prefab", [&] { replaceWithPrefab(go, rel); });
}

void MainWindow::unpackPrefab(quint64 id)
{
    modify("Unpack Prefab", [this, id] {
        if (GameObject* go = m_scene.findById(id)) go->prefab.clear();
    });
}

void MainWindow::hierarchyContextMenu(const QPoint& globalPos)
{
    QMenu menu;
    GameObject* sel = selectedObject();
    bool playing = isPlaying();
    if (sel) {
        menu.addAction("Copy", this, &MainWindow::copySelected);
    }
    if (!playing) {
        menu.addAction("Paste", this, &MainWindow::paste);
        menu.addSeparator();
        menu.addAction("Create Empty", this, [this] { createPreset("Empty"); });
        if (sel) {
            menu.addAction("Create Empty Child", this, [this, sel] { createPreset("Empty", sel); });
            menu.addSeparator();
            menu.addAction("Rename", this, [this] { m_hierarchy->editName(m_selected); });
            menu.addAction("Duplicate", this, &MainWindow::duplicateSelected);
            menu.addAction("Delete", this, &MainWindow::deleteSelected);
            if (sel->parent) {
                menu.addAction("Unparent", this, [this, sel] {
                    modify("Unparent", [this, sel] { m_scene.setParent(sel, nullptr); });
                });
            }
            menu.addSeparator();
            quint64 id = sel->id;
            menu.addAction("🧊 Create Prefab…", this, [this, id] { createPrefabFrom(id); });
        }
        menu.addSeparator();
        QMenu* sub = menu.addMenu("Create");
        const QList<QPair<QString, QString>> kinds = {
            {"Square", "Square"}, {"Circle", "Circle"}, {"Platform", "Platform"}, {"Physics Box", "PhysicsBox"},
            {"Physics Ball", "PhysicsBall"}, {"Particle System", "Particles"}, {"UI Button", "UIButton"},
            {"UI Text", "UIText"}, {"World Text", "Text"}, {"Tilemap", "Tilemap"}, {"Light 2D", "Light"},
            {"Camera", "Camera"}};
        for (const auto& k : kinds) {
            QString kind = k.second;
            sub->addAction(k.first, this, [this, kind] { createPreset(kind); });
        }
    }
    if (!menu.isEmpty())
        menu.exec(globalPos);
}

// ================================================================== Project 面板
void MainWindow::onAssetActivated(const QModelIndex& index)
{
    QString path = m_fsModel->filePath(index);
    QString kind = Project::kindOf(path);
    if (kind == "script")
        openScript(path);
    else if (kind == "scene")
        openScene(QFileInfo(path).completeBaseName());
    else if (kind == "prefab")
        instantiatePrefab(m_project.assetRel(path), m_sceneView->viewCenter());
    else if (kind == "image" || kind == "audio")
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void MainWindow::assetContextMenu(const QPoint& pos)
{
    QModelIndex idx = m_assetsView->indexAt(pos);
    QString path = idx.isValid() ? m_fsModel->filePath(idx) : m_project.root;
    QString folder = QFileInfo(path).isDir() ? path : QFileInfo(path).absolutePath();
    QMenu menu;
    menu.addAction("New Script…", this, [this] {
        QString rel = newScriptAsset();
        if (!rel.isEmpty())
            openScript(m_project.assetAbs(rel));
    });
    menu.addAction("New Folder…", this, [this, folder] {
        bool ok = false;
        QString n = QInputDialog::getText(this, "New Folder", "資料夾名稱：", QLineEdit::Normal, "NewFolder", &ok);
        if (ok && !n.trimmed().isEmpty())
            QDir(folder).mkpath(n.trimmed());
    });
    menu.addAction("Import Assets…", this, [this] {
        QStringList files = QFileDialog::getOpenFileNames(
            this, "匯入資源（圖片 / 腳本 / 音效 / Prefab）", QString(),
            "Assets (*.png *.jpg *.jpeg *.bmp *.gif *.js *.wav *.mp3 *.ogg *.m4a *.flac *.prefab)");
        for (const QString& f : files) {
            QString kind = Project::kindOf(f);
            QString sub = kind == "script" ? "/scripts/" : kind == "audio" ? "/audio/" : kind == "prefab" ? "/prefabs/" : "/sprites/";
            QDir().mkpath(m_project.assetsDir() + sub);
            QFile::copy(f, m_project.assetsDir() + sub + QFileInfo(f).fileName());
        }
        Assets::clearCache();
    });
    if (idx.isValid()) {
        menu.addSeparator();
        QString kind = Project::kindOf(path);
        if (kind == "script") {
            menu.addAction("Open", this, [this, path] { openScript(path); });
            menu.addAction("Open in External Editor", this, [path] { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); });
        } else if (kind == "prefab") {
            menu.addAction("放到場景中", this, [this, path] { instantiatePrefab(m_project.assetRel(path), m_sceneView->viewCenter()); });
        } else if (kind == "scene") {
            menu.addAction("Open Scene", this, [this, path] { openScene(QFileInfo(path).completeBaseName()); });
        }
        if (!m_project.assetRel(path).isEmpty() && !QFileInfo(path).isDir()) {
            QString rel = m_project.assetRel(path);
            menu.addAction("複製資源路徑（給腳本用）", this, [rel] { QApplication::clipboard()->setText(rel); });
        }
        menu.addAction("Reveal in Finder / Explorer", this, [path] { revealInFileManager(path); });
        menu.addAction("Delete", this, [this, idx, path] {
            if (QMessageBox::question(this, "刪除", "確定要永久刪除？\n" + path) == QMessageBox::Yes)
                m_fsModel->remove(idx);
        });
    }
    menu.exec(m_assetsView->viewport()->mapToGlobal(pos));
}

// ================================================================== Play 模式
void MainWindow::play()
{
    if (m_runtime) {   // 再按一次 = Stop
        stop();
        return;
    }
    if (m_project.root.isEmpty()) {
        m_playAct->setChecked(false);
        return;
    }
    saveAllScripts();
    if (m_clearOnPlay->isChecked())
        m_console->clear();
    Prefab::clearCache();
    m_runtime = new GameRuntime(&m_project, this);
    QJsonObject json = m_scene.toJson();
    json["name"] = m_sceneName;
    m_runtime->setSceneOverride(m_sceneName, json);   // 用目前（可能未存檔）的場景
    connect(m_runtime, &GameRuntime::quitRequested, this, &MainWindow::stop, Qt::QueuedConnection);
    connect(m_runtime, &GameRuntime::frameFinished, m_sceneView, qOverload<>(&QWidget::update));
    m_gameView->setRuntime(m_runtime);
    m_profiler->setRuntime(m_runtime);
    m_runtime->startWithJson(json);
    watchScripts();
    setPlayingUi(true);
    m_tabs->setCurrentWidget(m_gameView);
    m_gameView->setFocus();
}

void MainWindow::stop()
{
    if (!m_runtime)
        return;
    m_runtime->setPaused(true);
    m_gameView->setRuntime(nullptr);
    m_profiler->setRuntime(nullptr);
    if (!m_scriptWatcher.files().isEmpty())
        m_scriptWatcher.removePaths(m_scriptWatcher.files());
    m_pendingReloads.clear();
    GameRuntime* rt = m_runtime;
    m_runtime = nullptr;          // 從這裡開始 scene() 回到編輯中的場景
    rt->deleteLater();
    setPlayingUi(false);
    if (!m_scene.findById(m_selected))
        m_selected = 0;
    refresh(RefreshAll);
    if (m_tabs->currentWidget() == m_gameView)
        m_tabs->setCurrentWidget(m_sceneView);
    Log::info("■ 停止遊戲");
}

void MainWindow::togglePause()
{
    if (!m_runtime) {
        m_pauseAct->setChecked(false);
        return;
    }
    m_runtime->setPaused(!m_runtime->paused());
    m_pauseAct->setChecked(m_runtime->paused());
    m_gameView->update();
}

void MainWindow::setPlayingUi(bool playing)
{
    m_playAct->setChecked(playing);
    m_playAct->setText(playing ? "■  Stop" : "▶  Play");
    m_pauseAct->setEnabled(playing);
    m_pauseAct->setChecked(false);
    m_stepAct->setEnabled(playing);
    m_playBanner->setVisible(playing);
    m_hierarchy->setStructureEditable(!playing);
    for (QAction* a : m_editActions)
        a->setEnabled(!playing);
    if (playing) {
        m_liveSignature.clear();
        m_liveTimer.start();
        refresh(RefreshHierarchy | RefreshInspector);
    } else {
        m_liveTimer.stop();
    }
    updateTitle();
    statusBar()->showMessage(playing ? "▶ Play 模式（Game 分頁要先點一下才能接收鍵盤）" : "編輯模式", 4000);
    m_sceneView->update();
}

// ================================================================== Build
void MainWindow::showBuildDialog(bool runAfter)
{
    if (m_project.root.isEmpty())
        return;
    BuildDialog dlg(&m_project, runAfter, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    dlg.applyToProject();
    updateTitle();
    QSettings().setValue("buildDir/" + m_project.root, dlg.outputDir());
    doBuild(dlg.runAfter());
}

void MainWindow::doBuild(bool runAfter)
{
    if (m_project.root.isEmpty())
        return;
    if (isPlaying())
        stop();
    saveAllScripts();
    if (!m_undo->isClean())
        saveScene();
    QString outDir = QSettings().value("buildDir/" + m_project.root, m_project.root + "/Builds").toString();
    for (QDockWidget* d : findChildren<QDockWidget*>())
        if (d->objectName() == "ConsoleDock")
            d->raise();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString output = Builder::build(m_project, outDir, [](const QString& line) { Log::info(line); });
    QApplication::restoreOverrideCursor();
    if (output.isEmpty()) {
        QMessageBox::warning(this, "Build", "打包失敗，請看 Console 的訊息。");
        return;
    }
    statusBar()->showMessage("打包完成：" + output, 8000);
    if (runAfter) {
        Builder::launch(output);
    } else {
        auto r = QMessageBox::information(this, "Build", "打包完成！\n" + output, QMessageBox::Open | QMessageBox::Ok);
        if (r == QMessageBox::Open)
            revealInFileManager(output);
    }
}

// ================================================================== 其他
void MainWindow::closeEvent(QCloseEvent* e)
{
    if (isPlaying())
        stop();
    if (!maybeSaveScene() || !maybeSaveScripts()) {
        e->ignore();
        return;
    }
    QSettings().setValue("windowState", saveState());
    QSettings().setValue("windowGeometry", saveGeometry());
    e->accept();
}

void MainWindow::showApiHelp()
{
    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle("Script API");
    auto* lay = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser;
    browser->setHtml(R"HTML(
<h2>Script Format</h2>
<p>A script is a JavaScript file containing a single object literal. Top-level numeric, boolean, and string
fields are exposed in the Inspector and can be overridden per game object.</p>
<pre>{
    speed: 300,
    start() { },                   // once, before the first update
    update(dt) { },                // every frame; dt in seconds, affected by Time.timeScale
    lateUpdate(dt) { },            // every frame, after physics
    onCollisionEnter(other) { },   onCollisionExit(other) { },
    onTriggerEnter(other) { },     onTriggerExit(other) { },
    onClick(button) { }            // UIButton click; the method name is configurable
}</pre>
<h2>Members of this</h2>
<ul>
<li><b>gameObject</b>: name, tag, layer, active, x, y, alive, transform, destroy(), getComponent(type), addComponent(type), getScript(fileName), getScripts(), sendMessage(method, ...args), getParent()</li>
<li><b>transform</b>: x, y, position {x, y}, rotation, scale {x, y}</li>
<li><b>sprite</b> (SpriteRenderer): color, size, flipX, flipY, image, shape, frame, columns, rows, sortingOrder</li>
<li><b>rigidbody</b> (Rigidbody2D): vx, vy, velocity, isGrounded (read-only), gravityScale, bounciness, bodyType</li>
<li><b>collider</b> (BoxCollider2D): size, offset, isTrigger</li>
<li><b>text</b> (TextRenderer): text, fontSize, color</li>
<li><b>camera</b> (Camera): zoom, background, lighting, ambient</li>
</ul>
<p>Any component can be reached with getComponent(type), and every property shown in the Inspector is readable and
writable, including enabled. Examples: getComponent("Light2D").intensity, getComponent("Tilemap").collision.</p>
<h2>Component Commands</h2>
<ul>
<li>getComponent("SpriteAnimator").clip = "run" switches the active clip.</li>
<li>getComponent("ParticleSystem").emit = 30 emits 30 particles immediately.</li>
<li>getComponent("AudioSource").play = true starts playback; stop = true stops it.</li>
</ul>
<h2>Global Objects</h2>
<ul>
<li><b>Input</b>: getKey(name), getKeyDown(name), getKeyUp(name), getAxis("Horizontal" | "Vertical"), getMouseButton(i), getMouseButtonDown(i), getMouseButtonUp(i), mouseX, mouseY (world), mouseScreenX, mouseScreenY (screen)</li>
<li><b>Time</b>: time, deltaTime, unscaledDeltaTime, timeScale (writable), frameCount</li>
<li><b>Scene</b>: name, find(name), findWithTag(tag), findAllWithTag(tag), instantiate(source, x, y), create(name, x, y), destroy(obj), load(sceneName), reload()</li>
<li><b>Physics</b>: raycast(x, y, dirX, dirY, maxDistance, ignore, includeTriggers, layerMask) returns {gameObject, x, y, normalX, normalY, distance} or null; overlapPoint(x, y, layerMask) returns a game object or null; overlapCircle(x, y, r, layerMask) returns an array; layer(name) returns a layer index; mask(names) returns a bit mask, e.g. mask(["Ground", "Enemy"]); gravityX; gravityY</li>
<li><b>Audio</b>: play(clip, volume) returns a handle; playMusic(clip, volume); stopMusic(); stop(handle); stopAll()</li>
<li><b>Storage</b>: setItem(key, value), getItem(key, defaultValue), hasItem(key), removeItem(key), clear(). Data persists across runs.</li>
<li><b>Screen</b>: width, height, shake(amount, duration), screenToWorld(x, y)</li>
<li><b>Debug</b>: log(value), warn(value), error(value); console.log is also available</li>
<li><b>Game</b>: width, height, quit(), random(min, max)</li>
<li><b>Mathf</b>: clamp(v, a, b), lerp(a, b, t), moveTowards(current, target, maxDelta), distance(x1, y1, x2, y2)</li>
<li><b>GameData</b>: an empty object that persists across scene loads for the lifetime of the process</li>
<li><b>Draw</b>: line(x1, y1, x2, y2, color, width), rect(x, y, w, h, color, width), circle(x, y, r, color, width),
text(x, y, text, color), enabled. Debug shapes in world coordinates, drawn for the current frame only.</li>
</ul>
<h2>Tween, Timer, and Events</h2>
<ul>
<li><b>Tween.to(target, props, duration, easing, options)</b> animates numbers, colors ("#rrggbb" or "#aarrggbb"),
and {x, y} values on any object, including components and transforms. Options: delay, loop, yoyo, unscaled,
onComplete. Returns a handle with then(fn) and stop(). Easing names: linear, easeInQuad, easeOutQuad,
easeInOutQuad, easeInCubic, easeOutCubic, easeInOutCubic, easeInBack, easeOutBack, easeOutElastic,
easeOutBounce. A tween stops automatically when its target is destroyed.</li>
<li><b>Timer</b>: after(seconds, fn) and every(seconds, fn) return an id; cancel(id); cancelAll().
Pass {unscaled: true} as the third argument to ignore Time.timeScale.</li>
<li><b>Events</b>: on(name, fn), once(name, fn), off(name, fn), emit(name, ...args). A global message bus;
all listeners are cleared when a scene is loaded.</li>
</ul>
<h2>Collision Layers</h2>
<p>Each game object belongs to one of eight layers (Inspector, Layer field). Project Settings, Physics Layers,
defines which pairs of layers collide; pairs that are switched off neither block each other nor raise trigger or
collision events.</p>
<h2>Hot Reload</h2>
<p>Saving a script while the game is running reloads it in place. Functions are replaced; the current values of all
data fields are kept, so changing a field's initial value takes effect on the next Play.</p>
<h2>UIButton Actions</h2>
<p>If Target is empty, the button calls Method on the scripts of its own game object; otherwise it calls Method on
the game object named by Target. The special methods <code>load:SceneName</code> and <code>quit</code> load a scene
and quit the game, respectively.</p>
<h2>Coordinates</h2>
<p>One world unit equals one pixel, the Y axis points up, and positive rotation is counterclockwise. Screen-space (UI)
elements use pixel coordinates with the origin at the top-left corner and the Y axis pointing down; their position
denotes the top-left corner of the element.</p>
<p>Key names: a-z, 0-9, f1-f12, left, right, up, down, space, enter, escape, shift, ctrl, tab.</p>
)HTML");
    lay->addWidget(browser);
    dlg->resize(760, 700);
    dlg->show();
}
