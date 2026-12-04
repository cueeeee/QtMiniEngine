#include "GameView.h"
#include "GameRuntime.h"
#include "Input.h"
#include "Renderer.h"
#include "Scene.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

GameView::GameView(QWidget* parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(160, 90);
}

void GameView::setRuntime(GameRuntime* rt)
{
    if (m_rt)
        disconnect(m_rt, nullptr, this, nullptr);
    m_rt = rt;
    if (m_rt)
        connect(m_rt, &GameRuntime::frameFinished, this, qOverload<>(&QWidget::update));
    update();
}

// 以專案解析度的「高度」為基準縮放（跟 Unity 的正交攝影機一樣：視窗變寬就看到更多左右）
double GameView::uiScale() const
{
    if (!m_rt)
        return 1.0;
    double gh = m_rt->gameSize().height();
    return gh > 0 ? height() / gh : 1.0;
}

// 遊戲執行時，讓 W/A/S/D、Delete 等按鍵送到遊戲，而不是觸發編輯器的快捷鍵
bool GameView::event(QEvent* e)
{
    if (e->type() == QEvent::ShortcutOverride && m_rt) {
        auto* ke = static_cast<QKeyEvent*>(e);
        if (!(ke->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}

void GameView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (!m_rt || !m_rt->scene()) {
        p.fillRect(rect(), QColor(30, 30, 30));
        p.setPen(QColor(150, 150, 150));
        p.drawText(rect(), Qt::AlignCenter, placeholderText);
        return;
    }
    double s = uiScale();
    p.scale(s, s);
    QSizeF logical(width() / s, height() / s);
    CameraView cam = m_rt->cameraView();
    QElapsedTimer renderClock;
    renderClock.start();
    RenderOptions opt;
    opt.debug = &m_rt->debugShapes();
    Renderer::render(p, m_rt->scene(), cam, logical, opt);
    if (showColliders)
        Renderer::drawColliders(p, m_rt->scene(), Renderer::viewTransform(cam, logical) * p.transform());
    m_rt->recordRenderTime(renderClock.nsecsElapsed() / 1e6);
    if (showStats) {
        // FPS：用最近一秒的畫格數
        m_frames.append(m_fpsClock.isValid() ? m_fpsClock.elapsed() : 0);
        if (!m_fpsClock.isValid())
            m_fpsClock.start();
        while (!m_frames.isEmpty() && m_frames.first() < m_fpsClock.elapsed() - 1000)
            m_frames.removeFirst();
        int objects = int(m_rt->scene()->allInOrder().size());
        p.resetTransform();
        QString stats = QString("FPS %1   物件 %2").arg(m_frames.size()).arg(objects);
        QFont f = font();
        f.setPixelSize(12);
        p.setFont(f);
        QRectF box(width() - 150, 6, 144, 20);
        p.fillRect(box, QColor(0, 0, 0, 120));
        p.setPen(Qt::white);
        p.drawText(box, Qt::AlignCenter, stats);
    }
    if (m_rt->paused()) {
        p.resetTransform();
        p.fillRect(rect(), QColor(0, 0, 0, 90));
        p.setPen(Qt::white);
        QFont f = font();
        f.setPixelSize(28);
        f.setBold(true);
        p.setFont(f);
        p.drawText(rect(), Qt::AlignCenter, "❚❚ 暫停");
    }
}

void GameView::updateMouse(const QPointF& pos)
{
    double s = uiScale();
    Input::mouseScreen = pos / s;
    if (!m_rt || !m_rt->scene())
        return;
    QSizeF logical(width() / s, height() / s);
    QTransform view = Renderer::viewTransform(m_rt->cameraView(), logical);
    Input::mouseWorld = view.inverted().map(pos / s);
}

void GameView::keyPressEvent(QKeyEvent* e)
{
    Input::keyPressed(e);
    e->accept();
}

void GameView::keyReleaseEvent(QKeyEvent* e)
{
    Input::keyReleased(e);
    e->accept();
}

static int buttonIndex(Qt::MouseButton b)
{
    return b == Qt::LeftButton ? 0 : b == Qt::RightButton ? 1 : 2;
}

void GameView::mousePressEvent(QMouseEvent* e)
{
    setFocus();
    updateMouse(e->position());
    Input::mousePressed(buttonIndex(e->button()));
}

void GameView::mouseReleaseEvent(QMouseEvent* e)
{
    updateMouse(e->position());
    Input::mouseReleased(buttonIndex(e->button()));
}

void GameView::mouseMoveEvent(QMouseEvent* e) { updateMouse(e->position()); }

void GameView::focusOutEvent(QFocusEvent* e)
{
    Input::reset();   // 失去焦點時放開所有按鍵，避免角色一直跑
    QWidget::focusOutEvent(e);
}
