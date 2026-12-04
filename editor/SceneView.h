#pragma once
// SceneView —— 編輯器的場景視窗：格線、選取、移動/旋轉/縮放工具、平移縮放視角、拖放資源
#include "Renderer.h"
#include <QTimer>
#include <QWidget>

class MainWindow;
class QMimeData;
class GameObject;
class TilePalette;
class Tilemap;

class SceneView : public QWidget {
    Q_OBJECT
public:
    enum Tool { MoveTool, RotateTool, ScaleTool };

    explicit SceneView(MainWindow* win);
    void setTool(Tool t);
    Tool tool() const { return m_tool; }
    void frameSelected();
    void resetCamera();
    QPointF viewCenter() const { return m_cam.center; }
    void setTilePalette(TilePalette* p);

    // 顯示選項（View 選單）
    bool showGrid = true;
    bool showColliders = false;
    bool showLighting = false;

signals:
    void toolChanged(int tool);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    bool event(QEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void keyReleaseEvent(QKeyEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dragMoveEvent(QDragMoveEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    enum Drag { None, Pan, MoveFree, MoveX, MoveY, Rotate, ScaleUniform, ScaleX, ScaleY, TilePaint, TileRect };

    QTransform view() const;
    QTransform uiToWorld() const;
    void previewTick();
    QPointF toWorld(const QPointF& screen) const;
    GameObject* pick(const QPointF& world) const;
    Drag hitGizmo(const QPointF& screen) const;
    void drawGrid(QPainter& p);
    void drawGizmos(QPainter& p);
    void zoomAt(const QPointF& screen, double factor);
    QStringList droppedAssets(const QMimeData* mime) const;
    Tilemap* paintTarget() const;                 // Tile Palette 啟用且選取的是 Tilemap
    QPoint cellUnder(Tilemap* tm, const QPointF& screen) const;
    void paintCell(Tilemap* tm, const QPoint& cell);
    void paintLine(Tilemap* tm, QPoint a, const QPoint& b);
    void drawTileOverlay(QPainter& p, Tilemap* tm);

    MainWindow* m_win;
    CameraView m_cam;
    Tool m_tool = MoveTool;
    Drag m_drag = None;
    bool m_spaceHeld = false;
    bool m_dragUI = false;
    QTimer m_preview;
    QPointF m_lastScreen, m_pressWorld, m_startPos, m_startScale, m_center;
    TilePalette* m_palette = nullptr;
    QPoint m_hoverCell, m_lastCell, m_rectStart;
    bool m_hoverValid = false;
    bool m_tileErase = false;
    double m_startRot = 0, m_startAngle = 0, m_startDist = 1;
};
