#pragma once
// SceneView —— 編輯器的場景視窗：格線、選取、移動/旋轉/縮放工具、平移縮放視角、拖放資源
#include "Renderer.h"
#include <QTimer>
#include <QWidget>

class MainWindow;
class QMimeData;
class GameObject;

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
    enum Drag { None, Pan, MoveFree, MoveX, MoveY, Rotate, ScaleUniform, ScaleX, ScaleY };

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

    MainWindow* m_win;
    CameraView m_cam;
    Tool m_tool = MoveTool;
    Drag m_drag = None;
    bool m_spaceHeld = false;
    bool m_dragUI = false;
    QTimer m_preview;
    QPointF m_lastScreen, m_pressWorld, m_startPos, m_startScale, m_center;
    double m_startRot = 0, m_startAngle = 0, m_startDist = 1;
};
