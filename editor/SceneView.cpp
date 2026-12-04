#include "SceneView.h"
#include "MainWindow.h"
#include "Physics.h"
#include "Assets.h"
#include "TilePalette.h"
#include <QDragEnterEvent>
#include <QGuiApplication>
#include <QMimeData>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <climits>
#include <cmath>

static const double kGizmoLen = 70;   // 螢幕像素
static const double kPi = 3.14159265358979323846;

SceneView::SceneView(MainWindow* win) : m_win(win)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAcceptDrops(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_cam.zoom = 0.8;
    // 編輯模式下預覽選取物件的粒子效果
    m_preview.setInterval(33);
    connect(&m_preview, &QTimer::timeout, this, &SceneView::previewTick);
    m_preview.start();
}

void SceneView::previewTick()
{
    if (m_win->isPlaying() || !isVisible())
        return;
    GameObject* sel = m_win->selectedObject();
    bool any = false;
    for (GameObject* go : m_win->scene()->allInOrder()) {
        auto* ps = go->get<ParticleSystem>();
        if (!ps)
            continue;
        bool selected = sel && (go == sel || Scene::isAncestor(sel, go));
        if (selected && go->activeInHierarchy() && ps->enabled) {
            QPointF g(m_win->project()->gravityX, m_win->project()->gravityY);
            ps->simulate(0.033, go->worldPosition(), g);
            any = true;
        } else if (!ps->particles.empty()) {
            ps->reset();
            any = true;
        }
    }
    if (any)
        update();
}

void SceneView::setTool(Tool t)
{
    m_tool = t;
    emit toolChanged(t);
    update();
}

void SceneView::resetCamera()
{
    m_cam.center = QPointF(0, 0);
    m_cam.zoom = 0.8;
    update();
}

void SceneView::frameSelected()
{
    if (GameObject* go = m_win->selectedObject()) {
        m_cam.center = go->worldPosition();
        QRectF b = go->worldMatrix().mapRect(Renderer::localBounds(go));
        double size = std::max({b.width(), b.height(), 50.0});
        m_cam.zoom = std::clamp(std::min(width(), height()) * 0.5 / size, 0.05, 20.0);
        update();
    }
}

QTransform SceneView::view() const { return Renderer::viewTransform(m_cam, size()); }

// UI（螢幕座標）→ 世界座標：UI 畫在遊戲攝影機的框裡
QTransform SceneView::uiToWorld() const
{
    RenderOptions opt;
    opt.gameSize = QSize(m_win->project()->width, m_win->project()->height);
    opt.gameCamera = Renderer::mainCamera(m_win->scene());
    return Renderer::editorUiTransform(opt, QTransform());
}
QPointF SceneView::toWorld(const QPointF& s) const { return view().inverted().map(s); }

void SceneView::zoomAt(const QPointF& screen, double factor)
{
    QPointF before = toWorld(screen);
    m_cam.zoom = std::clamp(m_cam.zoom * factor, 0.05, 20.0);
    QPointF after = toWorld(screen);
    m_cam.center += before - after;
    update();
}

// ------------------------------------------------------------------ drawing
void SceneView::drawGrid(QPainter& p)
{
    p.fillRect(rect(), QColor(52, 52, 56));
    if (!showGrid)
        return;
    double spacing = 10;
    while (spacing * m_cam.zoom < 14)
        spacing *= 5;
    QPointF tl = toWorld(QPointF(0, 0));
    QPointF br = toWorld(QPointF(width(), height()));
    double minX = std::min(tl.x(), br.x()), maxX = std::max(tl.x(), br.x());
    double minY = std::min(tl.y(), br.y()), maxY = std::max(tl.y(), br.y());
    QTransform v = view();
    auto line = [&](double v1, bool vertical, const QColor& c) {
        p.setPen(QPen(c, 1));
        if (vertical)
            p.drawLine(v.map(QPointF(v1, minY)), v.map(QPointF(v1, maxY)));
        else
            p.drawLine(v.map(QPointF(minX, v1)), v.map(QPointF(maxX, v1)));
    };
    for (double x = std::floor(minX / spacing) * spacing; x <= maxX; x += spacing) {
        bool major = std::fmod(std::abs(x), spacing * 5) < 1e-6;
        line(x, true, major ? QColor(75, 75, 80) : QColor(62, 62, 66));
    }
    for (double y = std::floor(minY / spacing) * spacing; y <= maxY; y += spacing) {
        bool major = std::fmod(std::abs(y), spacing * 5) < 1e-6;
        line(y, false, major ? QColor(75, 75, 80) : QColor(62, 62, 66));
    }
    line(0, true, QColor(110, 160, 110));   // Y 軸
    line(0, false, QColor(170, 100, 100));  // X 軸
}

void SceneView::drawGizmos(QPainter& p)
{
    Scene* scene = m_win->scene();
    QTransform v = view();
    QSize game(m_win->project()->width, m_win->project()->height);
    p.setRenderHint(QPainter::Antialiasing);

    for (GameObject* go : scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        if (auto* col = go->get<BoxCollider2D>()) {
            AABB b = Physics::worldBox(go, col);
            QRectF r = v.mapRect(QRectF(b.minX, b.minY, b.maxX - b.minX, b.maxY - b.minY));
            p.setPen(QPen(col->isTrigger ? QColor(120, 200, 255) : QColor(120, 255, 120), 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r);
        }
        if (auto* cc = go->get<CircleCollider2D>()) {
            QTransform m = go->worldMatrix();
            double sc = std::max(std::hypot(m.m11(), m.m12()), std::hypot(m.m21(), m.m22()));
            QPointF c = v.map(m.map(cc->offset));
            double r = std::abs(cc->radius * sc) * m_cam.zoom;
            p.setPen(QPen(cc->isTrigger ? QColor(120, 200, 255) : QColor(120, 255, 120), 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, r, r);
        }
        if (auto* ps = go->get<ParticleSystem>(); ps && !go->get<SpriteRenderer>()) {
            QPointF c = v.map(go->worldPosition());
            p.setPen(QColor(255, 200, 90));
            p.drawText(QRectF(c - QPointF(10, 10), QSizeF(20, 20)), Qt::AlignCenter, "✨");
        }
        if (auto* as = go->get<AudioSource>(); as && !go->get<SpriteRenderer>()) {
            QPointF c = v.map(go->worldPosition()) + QPointF(14, -14);
            p.setPen(QColor(200, 200, 255));
            p.drawText(QRectF(c - QPointF(10, 10), QSizeF(20, 20)), Qt::AlignCenter, "🔊");
        }
        if (auto* light = go->get<Light2D>(); light && light->enabled) {
            QPointF c = v.map(go->worldPosition());
            if (go == m_win->selectedObject()) {   // 選取時顯示照明範圍
                QColor lc = light->color;
                lc.setAlpha(200);
                p.setPen(QPen(lc, 1, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                double r = light->radius * m_cam.zoom;
                p.drawEllipse(c, r, r);
            }
            if (!go->get<SpriteRenderer>()) {   // 沒有圖片的燈：畫一個小太陽圖示
                p.setPen(QPen(light->color, 1.5));
                p.setBrush(QColor(light->color.red(), light->color.green(), light->color.blue(), 160));
                p.drawEllipse(c, 5, 5);
                for (int i = 0; i < 8; ++i) {
                    double a = i * kPi / 4;
                    QPointF d(std::cos(a), std::sin(a));
                    p.drawLine(c + d * 8, c + d * 12);
                }
            }
        }
        if (auto* cam = go->get<Camera>()) {
            double w = game.width() / cam->zoom, h = game.height() / cam->zoom;
            QPointF c = go->worldPosition();
            QRectF r = v.mapRect(QRectF(c.x() - w / 2, c.y() - h / 2, w, h));
            p.setPen(QPen(QColor(230, 230, 230), 1.5));
            p.drawRect(r);
            p.drawText(r.topLeft() + QPointF(4, -4), "📷 " + go->name);
        }
        if (!go->get<SpriteRenderer>() && !go->get<TextRenderer>() && !go->get<Camera>() && !Renderer::isUI(go) &&
            !go->get<ParticleSystem>() && !go->get<CircleCollider2D>()) {
            QPointF c = v.map(go->worldPosition());
            p.setPen(QPen(QColor(200, 200, 200), 1));
            p.drawLine(c + QPointF(-6, 0), c + QPointF(6, 0));
            p.drawLine(c + QPointF(0, -6), c + QPointF(0, 6));
            p.drawEllipse(c, 4, 4);
        }
    }

    GameObject* sel = m_win->selectedObject();
    if (!sel || paintTarget())
        return;
    // 選取外框
    QTransform flip = QTransform::fromScale(1, -1);
    bool ui = Renderer::isUI(sel);
    QPolygonF poly = ui ? (uiToWorld() * v).map(QPolygonF(Renderer::uiBounds(sel)))
                        : (flip * sel->worldMatrix() * v).map(QPolygonF(Renderer::localBounds(sel)));
    p.setPen(QPen(QColor(255, 160, 40), 2));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(poly);
    if (ui)
        return;   // UI 元素直接拖曳移動
    QPointF c = v.map(sel->worldPosition());
    QPointF xEnd = c + QPointF(kGizmoLen, 0), yEnd = c + QPointF(0, -kGizmoLen);
    if (m_tool == MoveTool || m_tool == ScaleTool) {
        bool scale = m_tool == ScaleTool;
        p.setPen(QPen(QColor(230, 80, 80), 3));
        p.drawLine(c, xEnd);
        p.setPen(QPen(QColor(90, 210, 90), 3));
        p.drawLine(c, yEnd);
        p.setPen(Qt::NoPen);
        if (scale) {
            p.setBrush(QColor(230, 80, 80));
            p.drawRect(QRectF(xEnd - QPointF(6, 6), QSizeF(12, 12)));
            p.setBrush(QColor(90, 210, 90));
            p.drawRect(QRectF(yEnd - QPointF(6, 6), QSizeF(12, 12)));
            p.setBrush(QColor(220, 220, 220));
            p.drawRect(QRectF(c - QPointF(7, 7), QSizeF(14, 14)));
        } else {
            p.setBrush(QColor(230, 80, 80));
            p.drawPolygon(QPolygonF({xEnd + QPointF(10, 0), xEnd + QPointF(-2, -6), xEnd + QPointF(-2, 6)}));
            p.setBrush(QColor(90, 210, 90));
            p.drawPolygon(QPolygonF({yEnd + QPointF(0, -10), yEnd + QPointF(-6, 2), yEnd + QPointF(6, 2)}));
            p.setBrush(QColor(255, 220, 80, 180));
            p.drawRect(QRectF(c - QPointF(7, 7), QSizeF(14, 14)));
        }
    } else {
        p.setPen(QPen(QColor(90, 160, 255), 2.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, kGizmoLen, kGizmoLen);
        double a = -sel->worldRotation() * kPi / 180.0;
        p.drawLine(c, c + QPointF(std::cos(a), std::sin(a)) * kGizmoLen);
    }
}

void SceneView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    drawGrid(p);
    RenderOptions opt;
    opt.drawBackground = false;
    opt.editorMode = true;
    opt.gameSize = QSize(m_win->project()->width, m_win->project()->height);
    opt.gameCamera = Renderer::mainCamera(m_win->scene());
    opt.lighting = showLighting;
    Renderer::render(p, m_win->scene(), m_cam, size(), opt);
    if (showColliders)
        Renderer::drawColliders(p, m_win->scene(), view());
    Tilemap* tm = paintTarget();
    drawGizmos(p);
    if (tm)
        drawTileOverlay(p, tm);

    p.setPen(QColor(200, 200, 200));
    static const char* names[] = {"移動 (W)", "旋轉 (E)", "縮放 (R)"};
    static const char* tileModes[] = {"", "Tile 筆刷 (B)", "Tile 矩形 (U)", "Tile 橡皮擦 (X)"};
    QString toolName = tm ? QString(tileModes[m_palette->mode()]) : QString(names[m_tool]);
    if (tm && m_hoverValid)
        toolName += QString("  格子 (%1, %2)").arg(m_hoverCell.x()).arg(m_hoverCell.y());
    QString info = QString("%1   縮放 %2%   中鍵/右鍵/Alt+左鍵 平移，滾輪縮放，F 對焦")
                       .arg(toolName).arg(int(m_cam.zoom * 100));
    p.drawText(QRectF(8, height() - 22, width() - 16, 18), Qt::AlignLeft | Qt::AlignVCenter, info);
    if (m_win->isPlaying()) {
        p.setPen(QColor(255, 200, 80));
        p.drawText(QRectF(8, 6, width() - 16, 18), "▶ Play 中：這裡顯示即時的遊戲場景，可以選取、拖曳、改數值（停止後會還原）");
    }
}

// ------------------------------------------------------------------ picking
GameObject* SceneView::pick(const QPointF& world) const
{
    GameObject* best = nullptr;
    int bestOrder = INT_MIN;
    int index = 0, bestIndex = -1;
    for (GameObject* go : m_win->scene()->allInOrder()) {
        ++index;
        if (!go->activeInHierarchy())
            continue;
        int order = 0;
        if (Renderer::isUI(go)) {
            if (!uiToWorld().map(QPolygonF(Renderer::uiBounds(go))).containsPoint(world, Qt::OddEvenFill))
                continue;
            order = 100000;   // UI 永遠在最上層
            if (auto* b = go->get<UIButton>()) order += b->sortingOrder;
        } else {
            bool ok = false;
            QTransform inv = (QTransform::fromScale(1, -1) * go->worldMatrix()).inverted(&ok);
            if (!ok || !Renderer::localBounds(go).contains(inv.map(world)))
                continue;
        }
        if (auto* tm = go->get<Tilemap>(); tm && order < 100000) {
            // Tilemap：只有點到「有放 tile 的格子」才算選到
            bool ok2 = false;
            QTransform inv2 = go->worldMatrix().inverted(&ok2);
            if (!ok2 || tm->tileAt(tm->cellAt(inv2.map(world))) < 0)
                continue;
            order = tm->sortingOrder;
        } else if (order < 100000) {
            if (auto* sr = go->get<SpriteRenderer>())
                order = sr->sortingOrder;
            else if (auto* tr = go->get<TextRenderer>())
                order = tr->sortingOrder;
        }
        if (order > bestOrder || (order == bestOrder && index > bestIndex)) {
            best = go;
            bestOrder = order;
            bestIndex = index;
        }
    }
    return best;
}

static double distToSegment(QPointF p, QPointF a, QPointF b)
{
    QPointF ab = b - a, ap = p - a;
    double t = std::clamp(QPointF::dotProduct(ap, ab) / std::max(1e-9, QPointF::dotProduct(ab, ab)), 0.0, 1.0);
    QPointF d = p - (a + ab * t);
    return std::hypot(d.x(), d.y());
}

SceneView::Drag SceneView::hitGizmo(const QPointF& s) const
{
    GameObject* sel = m_win->selectedObject();
    if (!sel || Renderer::isUI(sel) || paintTarget())
        return None;
    QPointF c = view().map(sel->worldPosition());
    QPointF xEnd = c + QPointF(kGizmoLen, 0), yEnd = c + QPointF(0, -kGizmoLen);
    if (m_tool == RotateTool) {
        double d = std::hypot(s.x() - c.x(), s.y() - c.y());
        return std::abs(d - kGizmoLen) < 10 ? Rotate : None;
    }
    if (QRectF(c - QPointF(9, 9), QSizeF(18, 18)).contains(s))
        return m_tool == MoveTool ? MoveFree : ScaleUniform;
    if (distToSegment(s, c, xEnd + QPointF(10, 0)) < 7)
        return m_tool == MoveTool ? MoveX : ScaleX;
    if (distToSegment(s, c, yEnd + QPointF(0, -10)) < 7)
        return m_tool == MoveTool ? MoveY : ScaleY;
    return None;
}

// ------------------------------------------------------------------ mouse
void SceneView::mousePressEvent(QMouseEvent* e)
{
    setFocus();
    m_lastScreen = e->position();
    bool panGesture = e->button() == Qt::MiddleButton || e->button() == Qt::RightButton ||
                      (e->button() == Qt::LeftButton && ((e->modifiers() & Qt::AltModifier) || m_spaceHeld));
    if (panGesture) {
        m_drag = Pan;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;

    if (Tilemap* tm = paintTarget()) {   // ---- Tile 繪製
        QPoint cell = cellUnder(tm, e->position());
        if (e->modifiers() & Qt::ControlModifier) {   // 滴管：取用這格的 tile
            int t = tm->tileAt(cell);
            if (t >= 0) {
                m_palette->setTile(t);
                if (m_palette->mode() == TilePalette::Erase)
                    m_palette->setMode(TilePalette::Paint);
            }
            return;
        }
        m_tileErase = m_palette->mode() == TilePalette::Erase || (e->modifiers() & Qt::ShiftModifier);
        m_win->beginInteractive();
        if (m_palette->mode() == TilePalette::Rect) {
            m_drag = TileRect;
            m_rectStart = cell;
        } else {
            m_drag = TilePaint;
            m_lastCell = cell;
            paintCell(tm, cell);
        }
        update();
        return;
    }

    QPointF world = toWorld(e->position());
    m_pressWorld = world;
    Drag d = hitGizmo(e->position());
    if (d == None) {
        GameObject* hit = pick(world);
        m_win->select(hit ? hit->id : 0);
        if (hit)
            d = Renderer::isUI(hit) ? MoveFree : m_tool == MoveTool ? MoveFree : m_tool == RotateTool ? Rotate : ScaleUniform;
    }
    GameObject* sel = m_win->selectedObject();
    if (d == None || !sel)
        return;
    m_drag = d;
    m_dragUI = Renderer::isUI(sel);
    m_startPos = m_dragUI ? sel->transform()->position : sel->worldPosition();
    m_startRot = sel->transform()->rotation;
    m_startScale = sel->transform()->scale;
    m_center = sel->worldPosition();
    QPointF rel = world - m_center;
    m_startAngle = std::atan2(rel.y(), rel.x()) * 180.0 / kPi;
    m_startDist = std::max(1e-3, std::hypot(rel.x(), rel.y()));
    m_win->beginInteractive();
}

void SceneView::mouseMoveEvent(QMouseEvent* e)
{
    QPointF screen = e->position();
    if (m_drag == Pan) {
        QPointF d = screen - m_lastScreen;
        m_cam.center -= QPointF(d.x() / m_cam.zoom, -d.y() / m_cam.zoom);
        m_lastScreen = screen;
        update();
        return;
    }
    m_lastScreen = screen;
    if (Tilemap* tm = paintTarget()) {
        QPoint cell = cellUnder(tm, screen);
        bool changed = !m_hoverValid || cell != m_hoverCell;
        m_hoverCell = cell;
        m_hoverValid = true;
        if (m_drag == TilePaint && cell != m_lastCell) {
            paintLine(tm, m_lastCell, cell);
            m_lastCell = cell;
        }
        setCursor(Qt::CrossCursor);
        if (changed)
            update();
        return;
    }
    m_hoverValid = false;
    GameObject* sel = m_win->selectedObject();
    if (m_drag == None || !sel) {
        Drag h = hitGizmo(screen);
        setCursor(h == None ? Qt::ArrowCursor : Qt::PointingHandCursor);
        return;
    }
    bool snap = m_win->snapEnabled() || (e->modifiers() & Qt::ControlModifier);
    QPointF world = toWorld(screen);
    QPointF delta = world - m_pressWorld;
    Transform* t = sel->transform();
    auto snapTo = [snap](double v, double step) { return snap ? std::round(v / step) * step : v; };

    switch (m_drag) {
    case MoveFree:
    case MoveX:
    case MoveY: {
        if (m_dragUI) {   // UI：在螢幕座標中移動
            QTransform inv = uiToWorld().inverted();
            QPointF d = inv.map(world) - inv.map(m_pressWorld);
            t->position = QPointF(snapTo(m_startPos.x() + d.x(), 10), snapTo(m_startPos.y() + d.y(), 10));
            break;
        }
        QPointF np = m_startPos + QPointF(m_drag == MoveY ? 0 : delta.x(), m_drag == MoveX ? 0 : delta.y());
        np = QPointF(snapTo(np.x(), 10), snapTo(np.y(), 10));
        sel->setWorldPosition(np);
        break;
    }
    case Rotate: {
        QPointF rel = world - m_center;
        double angle = std::atan2(rel.y(), rel.x()) * 180.0 / kPi;
        t->rotation = snapTo(m_startRot + (angle - m_startAngle), 15);
        break;
    }
    case ScaleUniform:
    case ScaleX:
    case ScaleY: {
        QPointF rel = world - m_center;
        QPointF pressRel = m_pressWorld - m_center;
        double f = std::hypot(rel.x(), rel.y()) / m_startDist;
        double fx = std::abs(pressRel.x()) > 1e-3 ? rel.x() / pressRel.x() : 1.0;
        double fy = std::abs(pressRel.y()) > 1e-3 ? rel.y() / pressRel.y() : 1.0;
        if (m_drag == ScaleX)
            t->scale = QPointF(snapTo(m_startScale.x() * fx, 0.1), m_startScale.y());
        else if (m_drag == ScaleY)
            t->scale = QPointF(m_startScale.x(), snapTo(m_startScale.y() * fy, 0.1));
        else
            t->scale = QPointF(snapTo(m_startScale.x() * f, 0.1), snapTo(m_startScale.y() * f, 0.1));
        break;
    }
    default: break;
    }
    update();
}

void SceneView::mouseReleaseEvent(QMouseEvent*)
{
    Drag d = m_drag;
    m_drag = None;
    unsetCursor();
    if (d == None || d == Pan)
        return;
    if (d == TilePaint || d == TileRect) {
        Tilemap* tm = paintTarget();
        if (tm && d == TileRect && m_hoverValid) {
            QPoint a = m_rectStart, b = m_hoverCell;
            for (int y = std::min(a.y(), b.y()); y <= std::max(a.y(), b.y()); ++y)
                for (int x = std::min(a.x(), b.x()); x <= std::max(a.x(), b.x()); ++x)
                    paintCell(tm, QPoint(x, y));
        }
        m_win->endInteractive(m_tileErase ? "Erase Tiles" : "Paint Tiles");
        if (m_palette)
            m_palette->refresh();
        update();
        return;
    }
    QString text = (d == Rotate) ? "Rotate" : (d >= ScaleUniform) ? "Scale" : "Move";
    m_win->endInteractive(text);
}

void SceneView::wheelEvent(QWheelEvent* e)
{
    double steps = e->angleDelta().y();
    if (steps == 0)
        return;
    zoomAt(e->position(), std::pow(1.0015, steps));
}

bool SceneView::event(QEvent* e)
{
    if (e->type() == QEvent::NativeGesture) {   // macOS 觸控板雙指縮放
        auto* g = static_cast<QNativeGestureEvent*>(e);
        if (g->gestureType() == Qt::ZoomNativeGesture) {
            zoomAt(g->position(), 1.0 + g->value());
            return true;
        }
    }
    return QWidget::event(e);
}

void SceneView::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat())
        m_spaceHeld = true;
    if (m_palette && m_palette->target() && e->modifiers() == Qt::NoModifier) {
        switch (e->key()) {
        case Qt::Key_B: m_palette->setMode(TilePalette::Paint); return;
        case Qt::Key_U: m_palette->setMode(TilePalette::Rect); return;
        case Qt::Key_X: m_palette->setMode(TilePalette::Erase); return;
        case Qt::Key_Escape: m_palette->setMode(TilePalette::Off); return;
        default: break;
        }
    }
    QWidget::keyPressEvent(e);
}

void SceneView::keyReleaseEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat())
        m_spaceHeld = false;
    QWidget::keyReleaseEvent(e);
}

// ------------------------------------------------------------------ drag & drop（從 Project 面板拖圖片/腳本進來）
QStringList SceneView::droppedAssets(const QMimeData* mime) const
{
    QStringList out;
    for (const QUrl& u : mime->urls()) {
        QString rel = m_win->project()->assetRel(u.toLocalFile());
        QString kind = Project::kindOf(rel);
        if (!rel.isEmpty() && (kind == "image" || kind == "script" || kind == "prefab" || kind == "audio"))
            out << rel;
    }
    return out;
}

void SceneView::dragEnterEvent(QDragEnterEvent* e)
{
    if (!m_win->isPlaying() && !droppedAssets(e->mimeData()).isEmpty())
        e->acceptProposedAction();
}

void SceneView::dragMoveEvent(QDragMoveEvent* e) { e->acceptProposedAction(); }

void SceneView::dropEvent(QDropEvent* e)
{
    QPointF world = toWorld(e->position());
    for (const QString& rel : droppedAssets(e->mimeData())) {
        QString kind = Project::kindOf(rel);
        if (kind == "script" || kind == "audio") {
            GameObject* target = pick(world);
            if (!target)
                target = m_win->selectedObject();
            if (target && kind == "script")
                m_win->addScriptTo(target, rel);
            else if (target)
                m_win->addAudioTo(target, rel);
        } else if (kind == "prefab") {
            m_win->instantiatePrefab(rel, world);
        } else {
            m_win->createSpriteFromImage(rel, world);
            world += QPointF(20, -20);
        }
    }
    e->acceptProposedAction();
}

// ------------------------------------------------------------------ tile painting
void SceneView::setTilePalette(TilePalette* p)
{
    m_palette = p;
    connect(p, &TilePalette::changed, this, [this] {
        m_hoverValid = false;
        update();
    });
}

Tilemap* SceneView::paintTarget() const
{
    if (!m_palette || !m_palette->active())
        return nullptr;
    Tilemap* tm = m_palette->target();
    GameObject* sel = m_win->selectedObject();
    return (tm && sel == tm->gameObject && sel->activeInHierarchy()) ? tm : nullptr;
}

QPoint SceneView::cellUnder(Tilemap* tm, const QPointF& screen) const
{
    bool ok = false;
    QTransform inv = tm->gameObject->worldMatrix().inverted(&ok);
    return tm->cellAt(ok ? inv.map(toWorld(screen)) : QPointF());
}

void SceneView::paintCell(Tilemap* tm, const QPoint& cell)
{
    int t = m_tileErase ? -1 : m_palette->tile();
    if (tm->tileAt(cell) != t)
        tm->setTile(cell, t);
}

// Bresenham：快速拖曳時補上中間的格子，避免斷線
void SceneView::paintLine(Tilemap* tm, QPoint a, const QPoint& b)
{
    int dx = std::abs(b.x() - a.x()), dy = -std::abs(b.y() - a.y());
    int sx = a.x() < b.x() ? 1 : -1, sy = a.y() < b.y() ? 1 : -1;
    int err = dx + dy;
    for (int guard = 0; guard < 10000; ++guard) {
        paintCell(tm, a);
        if (a == b)
            break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; a.rx() += sx; }
        if (e2 <= dx) { err += dx; a.ry() += sy; }
    }
}

void SceneView::drawTileOverlay(QPainter& p, Tilemap* tm)
{
    QTransform m = tm->gameObject->worldMatrix() * view();
    p.setRenderHint(QPainter::Antialiasing, false);
    // 有內容範圍的淡格線
    QRect b = tm->bounds();
    if (b.isValid() && tm->cellSize.x() * m_cam.zoom >= 6) {
        b.adjust(-2, -2, 2, 2);
        p.setPen(QPen(QColor(255, 255, 255, 28), 1));
        for (int x = b.left(); x <= b.right() + 1; ++x) {
            QRectF top = tm->cellRect(QPoint(x, b.top())), bot = tm->cellRect(QPoint(x, b.bottom()));
            p.drawLine(m.map(QPointF(top.left(), top.top())), m.map(QPointF(bot.left(), bot.bottom())));
        }
        for (int y = b.top(); y <= b.bottom() + 1; ++y) {
            QRectF l = tm->cellRect(QPoint(b.left(), y)), r = tm->cellRect(QPoint(b.right(), y));
            p.drawLine(m.map(QPointF(l.left(), l.top())), m.map(QPointF(r.right(), r.top())));
        }
    }
    if (!m_hoverValid)
        return;
    QRect area(m_hoverCell, m_hoverCell);
    if (m_drag == TileRect)
        area = QRect(QPoint(std::min(m_rectStart.x(), m_hoverCell.x()), std::min(m_rectStart.y(), m_hoverCell.y())),
                     QPoint(std::max(m_rectStart.x(), m_hoverCell.x()), std::max(m_rectStart.y(), m_hoverCell.y())));
    QRectF local = tm->cellRect(area.topLeft()).united(tm->cellRect(area.bottomRight()));
    QPolygonF poly = m.map(QPolygonF(local));
    bool erase = m_palette->mode() == TilePalette::Erase || (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier);
    if (!erase) {   // 半透明預覽要畫的 tile
        QPixmap sheet = Assets::image(tm->tileset);
        if (!sheet.isNull()) {
            QRect src = tm->sourceRect(sheet, m_palette->tile());
            p.setOpacity(0.55);
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x)
                    p.drawPixmap(m.mapRect(tm->cellRect(QPoint(x, y))), sheet, src);
            p.setOpacity(1.0);
        }
    }
    p.setPen(QPen(erase ? QColor(255, 90, 90) : QColor(255, 200, 60), 2));
    p.setBrush(erase ? QColor(255, 60, 60, 50) : QColor(255, 200, 60, 30));
    p.drawPolygon(poly);
}
