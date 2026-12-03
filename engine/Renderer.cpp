#include "Renderer.h"
#include "Assets.h"
#include "Project.h"
#include "Scene.h"
#include <QFontMetricsF>
#include <QPolygonF>
#include <algorithm>

CameraView Renderer::mainCamera(Scene* scene)
{
    CameraView v;
    for (GameObject* go : scene->allInOrder()) {
        if (!go->activeInHierarchy())
            continue;
        auto* cam = go->get<Camera>();
        if (cam && cam->enabled) {
            v.center = go->worldPosition();
            v.zoom = cam->zoom;
            v.background = cam->background;
            break;
        }
    }
    return v;
}

QTransform Renderer::viewTransform(const CameraView& cam, const QSizeF& vp)
{
    QTransform t;
    t.translate(vp.width() / 2, vp.height() / 2);
    t.scale(cam.zoom, -cam.zoom);       // 世界座標 Y 向上 → 螢幕 Y 向下
    t.translate(-cam.center.x(), -cam.center.y());
    return t;
}

static QFont textFont(TextRenderer* tr)
{
    QFont f;
    f.setPixelSize(std::max(1, int(tr->fontSize)));
    f.setBold(tr->bold);
    return f;
}

static QRectF textRect(TextRenderer* tr)
{
    QFontMetricsF fm(textFont(tr));
    QRectF r = fm.boundingRect(QRectF(0, 0, 10000, 10000), Qt::AlignLeft | Qt::AlignTop, tr->text);
    double w = r.width(), h = r.height();
    double x = tr->alignment == TextRenderer::Left ? 0 : tr->alignment == TextRenderer::Right ? -w : -w / 2;
    return QRectF(x, -h / 2, w, h);
}

static void drawText(QPainter& p, TextRenderer* tr)
{
    p.setFont(textFont(tr));
    p.setPen(tr->color);
    int align = tr->alignment == TextRenderer::Left ? Qt::AlignLeft
              : tr->alignment == TextRenderer::Right ? Qt::AlignRight
                                                     : Qt::AlignHCenter;
    p.drawText(textRect(tr), align | Qt::AlignVCenter, tr->text);
}

static void drawShapeOrImage(QPainter& p, SpriteRenderer* sr, const QRectF& r)
{
    QPixmap pm = Assets::image(sr->image);
    if (!pm.isNull()) {
        p.setOpacity(p.opacity() * sr->color.alphaF());
        p.drawPixmap(r, pm, QRectF(sr->sourceRect(pm)));
        return;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(sr->color);
    switch (sr->shape) {
    case SpriteRenderer::Ellipse: p.drawEllipse(r); break;
    case SpriteRenderer::Triangle:
        p.drawPolygon(QPolygonF({QPointF(r.center().x(), r.top()), r.bottomRight(), r.bottomLeft()}));
        break;
    default: p.drawRect(r); break;
    }
}

static void drawSprite(QPainter& p, SpriteRenderer* sr)
{
    QRectF r(-sr->size.x() / 2, -sr->size.y() / 2, sr->size.x(), sr->size.y());
    if (sr->flipX || sr->flipY)
        p.scale(sr->flipX ? -1 : 1, sr->flipY ? -1 : 1);
    drawShapeOrImage(p, sr, r);
}

static void drawParticles(QPainter& p, ParticleSystem* ps)
{
    p.setPen(Qt::NoPen);
    for (const auto& pt : ps->particles) {
        double t = std::clamp(pt.age / pt.life, 0.0, 1.0);
        double size = ps->startSize + (ps->endSize - ps->startSize) * t;
        if (size <= 0.01)
            continue;
        const QColor& a = ps->startColor;
        const QColor& b = ps->endColor;
        QColor c = QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                                    a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
        p.setBrush(c);
        QRectF r(pt.pos.x() - size / 2, pt.pos.y() - size / 2, size, size);
        if (ps->shape == ParticleSystem::Square)
            p.drawRect(r);
        else
            p.drawEllipse(r);
    }
}

static void drawButton(QPainter& p, UIButton* b)
{
    QRectF r(0, 0, b->size.x(), b->size.y());
    QColor bg = !b->interactable ? b->normalColor.darker(140)
              : b->pressed       ? b->pressedColor
              : b->hovered       ? b->hoverColor
                                 : b->normalColor;
    p.setPen(QPen(bg.darker(130), 2));
    p.setBrush(bg);
    p.drawRoundedRect(r.adjusted(1, 1, -1, -1), b->cornerRadius, b->cornerRadius);
    QFont f;
    f.setPixelSize(std::max(1, int(b->fontSize)));
    f.setBold(true);
    p.setFont(f);
    p.setPen(b->interactable ? b->textColor : b->textColor.darker(150));
    p.drawText(r, Qt::AlignCenter, b->text);
}

bool Renderer::isUI(GameObject* go)
{
    auto* tr = go->get<TextRenderer>();
    auto* sr = go->get<SpriteRenderer>();
    return go->get<UIButton>() || (tr && tr->screenSpace) || (sr && sr->screenSpace);
}

QRectF Renderer::uiBounds(GameObject* go)
{
    QRectF r;
    QPointF pos = go->transform()->position;
    QPointF sc = go->transform()->scale;
    auto add = [&](const QRectF& local) {
        QRectF m(pos.x() + local.x() * sc.x(), pos.y() + local.y() * sc.y(), local.width() * sc.x(),
                 local.height() * sc.y());
        r = r.isNull() ? m.normalized() : r.united(m.normalized());
    };
    if (auto* b = go->get<UIButton>())
        add(QRectF(0, 0, b->size.x(), b->size.y()));
    if (auto* sr = go->get<SpriteRenderer>(); sr && sr->screenSpace)
        add(QRectF(0, 0, sr->size.x(), sr->size.y()));
    if (auto* tr = go->get<TextRenderer>(); tr && tr->screenSpace) {
        QRectF t = textRect(tr);
        add(QRectF(t.x(), 0, t.width(), t.height()));
    }
    return r;
}

QTransform Renderer::editorUiTransform(const RenderOptions& opt, const QTransform& view)
{
    const CameraView& gc = opt.gameCamera;
    QTransform screenToWorld;
    screenToWorld.translate(gc.center.x(), gc.center.y());
    screenToWorld.scale(1.0 / gc.zoom, -1.0 / gc.zoom);
    screenToWorld.translate(-opt.gameSize.width() / 2.0, -opt.gameSize.height() / 2.0);
    return screenToWorld * view;
}

QRectF Renderer::localBounds(GameObject* go)
{
    QRectF r;
    if (auto* sr = go->get<SpriteRenderer>(); sr && !sr->screenSpace)
        r = QRectF(-sr->size.x() / 2, -sr->size.y() / 2, sr->size.x(), sr->size.y());
    if (auto* tr = go->get<TextRenderer>(); tr && !tr->screenSpace)
        r = r.isNull() ? textRect(tr) : r.united(textRect(tr));
    if (auto* cc = go->get<CircleCollider2D>(); cc && r.isNull())
        r = QRectF(cc->offset.x() - cc->radius, -cc->offset.y() - cc->radius, cc->radius * 2, cc->radius * 2);
    if (r.isNull())
        r = QRectF(-20, -20, 40, 40);
    return r;
}

void Renderer::render(QPainter& p, Scene* scene, const CameraView& cam, const QSizeF& vp, const RenderOptions& opt)
{
    p.save();
    bool smooth = !(Project::current() && Project::current()->pixelArt);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
    p.setRenderHint(QPainter::TextAntialiasing);
    if (opt.drawBackground)
        p.fillRect(QRectF(QPointF(0, 0), vp), cam.background);

    const QTransform base = p.transform();                  // 外層可能有縮放（遊戲視窗縮放）
    const QTransform view = viewTransform(cam, vp) * base;
    const QTransform flip = QTransform::fromScale(1, -1);   // 讓圖片 / 文字在 Y 向上世界中保持正向

    struct Item {
        int order;
        int index;
        GameObject* go;
        Component* comp;
    };
    QList<Item> world, ui;
    int index = 0;
    for (GameObject* go : scene->allInOrder()) {
        ++index;
        if (!go->activeInHierarchy())
            continue;
        for (const auto& c : go->components) {
            if (!c->enabled)
                continue;
            Component* comp = c.get();
            if (auto* sr = dynamic_cast<SpriteRenderer*>(comp))
                (sr->screenSpace ? ui : world).append({sr->sortingOrder, index, go, comp});
            else if (auto* tr = dynamic_cast<TextRenderer*>(comp))
                (tr->screenSpace ? ui : world).append({tr->sortingOrder, index, go, comp});
            else if (auto* ps = dynamic_cast<ParticleSystem*>(comp))
                world.append({ps->sortingOrder, index, go, comp});
            else if (auto* b = dynamic_cast<UIButton*>(comp))
                ui.append({b->sortingOrder, index, go, comp});
        }
    }
    auto byOrder = [](const Item& a, const Item& b) {
        return a.order != b.order ? a.order < b.order : a.index < b.index;
    };
    std::stable_sort(world.begin(), world.end(), byOrder);
    std::stable_sort(ui.begin(), ui.end(), byOrder);

    for (const Item& it : world) {
        p.save();
        if (auto* ps = dynamic_cast<ParticleSystem*>(it.comp)) {
            p.setTransform(view);   // 粒子是世界座標
            drawParticles(p, ps);
        } else {
            p.setTransform(flip * it.go->worldMatrix() * view);
            if (auto* sr = dynamic_cast<SpriteRenderer*>(it.comp))
                drawSprite(p, sr);
            else
                drawText(p, static_cast<TextRenderer*>(it.comp));
        }
        p.restore();
    }

    // UI（螢幕座標）：遊戲中直接畫在畫面上；編輯器中畫在遊戲攝影機框裡
    QTransform uiTransform = opt.editorMode ? editorUiTransform(opt, view) : base;
    for (const Item& it : ui) {
        p.save();
        QPointF pos = it.go->transform()->position;
        QTransform local;
        local.translate(pos.x(), pos.y());
        local.scale(it.go->transform()->scale.x(), it.go->transform()->scale.y());
        p.setTransform(local * uiTransform, false);
        if (auto* tr = dynamic_cast<TextRenderer*>(it.comp)) {
            QRectF r = textRect(tr);
            p.translate(0, r.height() / 2);   // position = 文字的上緣
            drawText(p, tr);
        } else if (auto* sr = dynamic_cast<SpriteRenderer*>(it.comp)) {
            drawShapeOrImage(p, sr, QRectF(0, 0, sr->size.x(), sr->size.y()));
        } else if (auto* b = dynamic_cast<UIButton*>(it.comp)) {
            drawButton(p, b);
        }
        p.restore();
    }
    p.restore();
}
