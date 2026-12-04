#pragma once
// MainWindow —— 編輯器主視窗：
//   Hierarchy（左） | Scene / Game / 腳本分頁（中） | Inspector（右）
//   Project 資源 + Console（下）
// Play 模式時，scene() 會回傳「執行中的場景」，所以 Hierarchy / Inspector / Scene 都顯示即時狀態。
#include "Project.h"
#include "Scene.h"
#include <QJsonObject>
#include <QMainWindow>
#include <QFileSystemWatcher>
#include <QTimer>
#include <functional>

class QAction;
class QFileSystemModel;
class QPlainTextEdit;
class QTabWidget;
class QTreeView;
class QUndoStack;
class QCheckBox;
class QLabel;
class GameRuntime;
class GameView;
class HierarchyPanel;
class InspectorPanel;
class SceneView;
class ScriptEditor;
class AssetIconProvider;
class TilePalette;
class ProfilerPanel;
class QDockWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    enum Refresh { RefreshViews = 1, RefreshHierarchy = 2, RefreshInspector = 4, RefreshValues = 8, RefreshAll = 7 };

    MainWindow();
    ~MainWindow() override;

    bool openProject(const QString& dir);
    bool showHub();                     // 顯示 Project Hub；選了專案回傳 true
    void applyDefaultLayout();

    // ---- 給各面板使用的 API
    Scene* scene();                     // 編輯模式 = 編輯中的場景；Play 模式 = 執行中的場景
    Project* project() { return &m_project; }
    quint64 selectedId() const { return m_selected; }
    GameObject* selectedObject() { return scene()->findById(m_selected); }
    void select(quint64 id);
    bool isPlaying() const { return m_runtime != nullptr; }
    bool snapEnabled() const;

    // 所有對場景的修改都經過這裡 → 自動支援 Undo / Redo（Play 模式直接套用、不記錄）
    void modify(const QString& text, const std::function<void()>& fn, const QString& mergeTag = {},
                int refresh = RefreshAll);
    void beginInteractive();
    void endInteractive(const QString& text);
    void restoreScene(const QJsonObject& json);
    void refresh(int flags);

    GameObject* createPreset(const QString& kind, GameObject* parent = nullptr);
    GameObject* createSpriteFromImage(const QString& relPath, const QPointF& worldPos);
    GameObject* instantiatePrefab(const QString& relPath, const QPointF& worldPos);
    void addScriptTo(GameObject* go, const QString& relPath);
    void addAudioTo(GameObject* go, const QString& relPath);
    QString newScriptAsset(const QString& suggestedName = QString());   // 回傳 assets 相對路徑
    void openScript(const QString& absPath, int line = 0);
    void openScene(const QString& name);
    void showTilePalette(bool startPainting);

    // Prefab
    void createPrefabFrom(quint64 id);
    void applyPrefab(quint64 id);
    void revertPrefab(quint64 id);
    void unpackPrefab(quint64 id);

protected:
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;

private:
    void buildUi();
    void buildMenus();
    void connectLog();
    void updateTitle();
    bool maybeSaveScene();
    bool maybeSaveScripts();
    bool saveScene();
    void saveSceneAs();
    void newScene();
    void showProjectSettings();
    void showBuildDialog(bool runAfter);
    void doBuild(bool runAfter);
    void play();
    void stop();
    void togglePause();
    void setPlayingUi(bool playing);
    void liveTick();
    void saveAllScripts();
    void deleteSelected();
    void duplicateSelected();
    void copySelected();
    void paste();
    void showApiHelp();
    void assetContextMenu(const QPoint& pos);
    void hierarchyContextMenu(const QPoint& globalPos);
    void onAssetActivated(const QModelIndex& index);
    void flushRefresh();
    void replaceWithPrefab(GameObject* go, const QString& relPath);
    void watchScripts();
    void onScriptFileChanged(const QString& absPath);

    Project m_project;
    Scene m_scene;
    QString m_sceneName;
    quint64 m_selected = 0;
    QUndoStack* m_undo = nullptr;
    GameRuntime* m_runtime = nullptr;

    QTabWidget* m_tabs = nullptr;
    SceneView* m_sceneView = nullptr;
    GameView* m_gameView = nullptr;
    HierarchyPanel* m_hierarchy = nullptr;
    InspectorPanel* m_inspector = nullptr;
    QTreeView* m_assetsView = nullptr;
    QFileSystemModel* m_fsModel = nullptr;
    AssetIconProvider* m_icons = nullptr;
    QPlainTextEdit* m_console = nullptr;
    QCheckBox* m_clearOnPlay = nullptr;
    QLabel* m_playBanner = nullptr;
    TilePalette* m_tilePalette = nullptr;
    QDockWidget* m_tileDock = nullptr;
    ProfilerPanel* m_profiler = nullptr;
    QDockWidget* m_profilerDock = nullptr;
    QFileSystemWatcher m_scriptWatcher;   // Play 中腳本存檔 → 熱重載
    QSet<QString> m_pendingReloads;

    QAction* m_playAct = nullptr;
    QAction* m_pauseAct = nullptr;
    QAction* m_stepAct = nullptr;
    QAction* m_snapAct = nullptr;
    QList<QAction*> m_editActions;     // Play 模式時停用（會改變場景結構的動作）

    QTimer m_liveTimer;                // Play 模式：定期同步 Hierarchy / Inspector
    QString m_liveSignature;
    QJsonObject m_interactiveBefore;
    bool m_interactive = false;
    int m_pendingRefresh = 0;
};
