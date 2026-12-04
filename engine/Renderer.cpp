#include "Renderer.h"
#include "Assets.h"
#include "Physics.h"
#include "Project.h"
#include "Scene.h"
#include <QElapsedTimer>
#include <QFontMetricsF>
#include <QRadialGradient>
#include <cmath>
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
            v.lighting = cam->lighting;
            v.ambient = cam->ambient;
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

static void drawTilemap(QPainter& p, Tilemap* tm, const QRectF& visibleFlipped)
{
    QPixmap sheet = Assets::image(tm->tileset);
    for (auto it = tm->cells.constBegin(); it != tm->cells.constEnd(); ++it) {
        QRectF cell = tm->cellRect(it.key());
        QRectF target(cell.x(), -cell.y() - cell.height(), cell.width(), cell.height());   // 翻轉後的座標
        if (!target.intersects(visibleFlipped))
            continue;
        target.adjust(-0.02, -0.02, 0.02, 0.02);   // 避免縮放時格子之間出現細縫
        if (!sheet.isNull()) {
            p.drawPixmap(target, sheet, QRectF(tm->sourceRect(sheet, it.value())));
        } else {
            QColor c = QColor::fromHsv((it.value() * 47) % 360, 120, 200);
            p.fillRect(target, c);
        }
    }
}

// 光照：先填環境光，再用「相加」把每盞燈畫上去，最後用「相乘」蓋在畫面上
static void renderLighting(QPainter& p, Scene* scene, const QColor& ambient, const CameraView& cam,
                           const QSizeF& vp, const QTransform& base, bool animate)
{
    static QElapsedTimer clock;
    if (!clock.isValid())
        clock.start();
    double t = clock.elapsed() / 1000.0;
    QSize size(std::max(1, int(std::ceil(vp.width()))), std::max(1, int(std::ceil(vp.height()))));
    QImage lm(size, QImage::Format_ARGB32_Premultiplied);
    lm.fill(ambient);
    QPainter lp(&lm);
    lp.setRenderHint(QPainter::Antialiasing);
    lp.setCompositionMode(QPainter::CompositionMode_Plus);
    lp.setPen(Qt::NoPen);
    QTransform view = Renderer::viewTransform(cam, vp);
    for (GameObject* go : scene->allInOrder()) {
        auto* light = go->get<Light2D>();
        if (!light || !light->enabled || !go->activeInHierarchy())
            continue;
        double intensity = light->intensity;
        if (animate && light->flicker > 0) {
            double seed = double(go->id % 97);
            double f = 0.5 + 0.25 * std::sin(t * 11.0 + seed) + 0.25 * std::sin(t * 23.7 + seed * 2.0);
            intensity *= 1.0 - light->flicker * f * 0.6;
        }
        QPointF c = view.map(go->worldPosition());
        double r = light->radius * cam.zoom;
        if (r < 1)
            continue;
        auto scaled = [intensity](const QColor& col, double k) {
            return QColor(std::min(255, int(col.red() * intensity * k)), std::min(255, int(col.green() * intensity * k)),
                          std::min(255, int(col.blue() * intensity * k)));
        };
        QRadialGradient g(c, r);
        g.setColorAt(0.0, scaled(light->color, 1.0));
        g.setColorAt(0.45, scaled(light->color, 0.55));
        g.setColorAt(1.0, Qt::black);
        lp.setBrush(g);
        lp.drawEllipse(c, r, r);
    }
    lp.end();
    p.save();
    p.setTransform(base);
    p.setCompositionMode(QPainter::CompositionMode_Multiply);
    p.drawImage(QRectF(QPointF(0, 0), vp), lm);
    p.restore();
}

void Renderer::drawColliders(QPainter& p, Scene* scene, const QTransform& view)
{
    p.save();
    p.resetTransform();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    for (const ColliderShape& s : Physics::collectShapes(scene)) {
        QColor c = s.trigger ? QColor(120, 200, 255) : QColor(120, 255, 120);
        if (dynamic_cast<Tilemap*>(s.comp))
            c = QColor(255, 180, 90);
        p.setPen(QPen(c, 1, Qt::DashLine));
        if (s.circle) {
            QPointF center = view.map(s.center);
            double r = s.radius * std::hypot(view.m11(), view.m12());
            p.drawEllipse(center, r, r);
        } else {
            p.drawRect(view.mapRect(QRectF(s.box.minX, s.box.minY, s.box.maxX - s.box.minX, s.box.maxY - s.box.minY)));
        }
    }
    p.restore();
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
    if (auto* tm = go->get<Tilemap>(); tm && !tm->cells.isEmpty()) {
        QRect b = tm->bounds();
        QRectF up = tm->cellRect(b.topLeft()).united(tm->cellRect(b.bottomRight()));   // Y 向上
        QRectF down(up.x(), -up.bottom(), up.width(), up.height());
        r = r.isNull() ? down : r.united(down);
    }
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
            else if (auto* tm = dynamic_cast<Tilemap*>(comp))
                world.append({tm->sortingOrder, index, go, comp});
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
        } else if (auto* tm = dynamic_cast<Tilemap*>(it.comp)) {
            QTransform t = flip * it.go->worldMatrix() * view;
            p.setTransform(t);
            // 只畫看得到的格子
            QRectF visible = t.inverted().mapRect(QRectF(QPointF(0, 0), vp * 1.0)).adjusted(-2, -2, 2, 2);
            drawTilemap(p, tm, visible);
        } else {
            p.setTransform(flip * it.go->worldMatrix() * view);
            if (auto* sr = dynamic_cast<SpriteRenderer*>(it.comp))
                drawSprite(p, sr);
            else
                drawText(p, static_cast<TextRenderer*>(it.comp));
        }
        p.restore();
    }

    // 2D 光照
    bool lit = opt.lighting && (opt.editorMode ? opt.gameCamera.lighting : cam.lighting);
    if (lit)
        renderLighting(p, scene, opt.editorMode ? opt.gameCamera.ambient : cam.ambient, cam, vp, base,
                       opt.animateLights && !opt.editorMode);

    // 腳本的除錯圖形
    if (opt.debug && !opt.debug->isEmpty()) {
        p.save();
        p.setTransform(view);
        for (const DebugShape& d : *opt.debug) {
            QPen pen(d.color, d.width / std::max(0.01, cam.zoom));
            pen.setCosmetic(false);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            switch (d.kind) {
            case DebugShape::Line: p.drawLine(d.a, d.b); break;
            case DebugShape::Rect: p.drawRect(QRectF(d.a, QSizeF(d.b.x(), d.b.y()))); break;
            case DebugShape::Circle: p.drawEllipse(d.a, d.radius, d.radius); break;
            case DebugShape::Text: {
                p.save();
                QPointF s = view.map(d.a);
                p.setTransform(base);
                p.setPen(d.color);
                p.drawText(base.inverted().map(s), d.text);
                p.restore();
                break;
            }
            }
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
