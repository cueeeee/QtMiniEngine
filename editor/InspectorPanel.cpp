#include "InspectorPanel.h"
#include "Project.h"
#include "MainWindow.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QHash>
#include <QVBoxLayout>
#include <cmath>

// ------------------------------------------------------------------ ScrubLabel
ScrubLabel::ScrubLabel(const QString& text, QDoubleSpinBox* target, QWidget* parent)
    : QLabel(text, parent), m_target(target)
{
    setCursor(Qt::SizeHorCursor);
    setToolTip("左右拖曳可調整數值（按住 Shift 微調）");
}

void ScrubLabel::mousePressEvent(QMouseEvent* e)
{
    m_dragging = true;
    m_lastX = e->globalPosition().x();
}

void ScrubLabel::mouseMoveEvent(QMouseEvent* e)
{
    if (!m_dragging)
        return;
    double dx = e->globalPosition().x() - m_lastX;
    m_lastX = e->globalPosition().x();
    double factor = (e->modifiers() & Qt::ShiftModifier) ? 0.1 : 1.0;
    m_target->setValue(m_target->value() + dx * m_target->singleStep() * factor);
}

void ScrubLabel::mouseReleaseEvent(QMouseEvent*) { m_dragging = false; }

// ------------------------------------------------------------------ helpers
namespace {
Component* resolve(MainWindow* w, quint64 goId, int index)
{
    GameObject* go = w->scene()->findById(goId);
    if (!go || index < 0 || index >= int(go->components.size()))
        return nullptr;
    return go->components[size_t(index)].get();
}

QDoubleSpinBox* makeSpin(double value, const Property& p)
{
    auto* s = new QDoubleSpinBox;
    s->setRange(std::max(p.minimum, -1e7), std::min(p.maximum, 1e7));
    s->setDecimals(p.step < 0.1 ? 3 : 2);
    s->setSingleStep(p.step);
    s->setKeyboardTracking(false);
    s->setValue(value);
    s->setMinimumWidth(60);
    s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    return s;
}

void setColorButton(QPushButton* b, const QColor& c)
{
    b->setText(c.alpha() == 255 ? c.name() : c.name(QColor::HexArgb));
    int lum = qGray(c.rgb());
    b->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:1px solid #222;border-radius:3px;padding:3px;}")
                         .arg(c.name(), lum > 140 ? "#000" : "#fff"));
}

const char* iconFor(const QString& type)
{
    static const QHash<QString, const char*> icons = {
        {"Transform", "✥"}, {"SpriteRenderer", "🖼"}, {"SpriteAnimator", "🎞"}, {"TextRenderer", "🔤"},
        {"UIButton", "🔘"}, {"Rigidbody2D", "⚙"}, {"BoxCollider2D", "▢"}, {"CircleCollider2D", "◯"},
        {"Camera", "📷"}, {"ParticleSystem", "✨"}, {"AudioSource", "🔊"}, {"Script", "📜"},
        {"Light2D", "💡"}, {"Tilemap", "▦"}};
    return icons.value(type, "◆");
}
}

// ------------------------------------------------------------------ InspectorPanel
InspectorPanel::InspectorPanel(MainWindow* win) : m_win(win)
{
    setWidgetResizable(true);
    setMinimumWidth(300);
    rebuild(nullptr);
}

QString InspectorPanel::tagFor(GameObject* go, Component* c, const QString& prop) const
{
    return QString("%1/%2/%3").arg(go->id).arg(go->componentIndex(c)).arg(prop);
}

void InspectorPanel::refreshValues()
{
    for (const auto& r : m_refreshers)
        r();
}

void InspectorPanel::rebuild(GameObject* go)
{
    m_refreshers.clear();
    m_shownId = go ? go->id : 0;
    auto* content = new QWidget;
    auto* lay = new QVBoxLayout(content);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(8);
    if (!go) {
        auto* hint = new QLabel("在 Hierarchy 或 Scene 中選取物件");
        hint->setAlignment(Qt::AlignCenter);
        hint->setStyleSheet("color:#888; padding:30px;");
        lay->addWidget(hint);
    } else {
        if (m_win->isPlaying()) {
            auto* warn = new QLabel("▶ Play 模式：可即時調整數值，但停止後會還原");
            warn->setWordWrap(true);
            warn->setStyleSheet("background:#5a4a1a;color:#ffd970;padding:6px;border-radius:4px;");
            lay->addWidget(warn);
        }
        lay->addWidget(buildHeader(go));
        for (const auto& c : go->components)
            lay->addWidget(buildComponent(go, c.get()));
        if (!m_win->isPlaying())
            lay->addWidget(buildAddButton(go));
    }
    lay->addStretch(1);
    setWidget(content);   // 舊的內容會被自動刪除
}

QWidget* InspectorPanel::buildHeader(GameObject* go)
{
    auto* box = new QFrame;
    box->setObjectName("inspectorHeader");
    auto* form = new QFormLayout(box);
    form->setContentsMargins(8, 8, 8, 8);
    quint64 id = go->id;

    auto* row = new QHBoxLayout;
    auto* active = new QCheckBox;
    active->setChecked(go->active);
    active->setToolTip("Active");
    auto* name = new QLineEdit(go->name);
    row->addWidget(active);
    row->addWidget(name, 1);
    form->addRow(row);

    auto* tag = new QComboBox;
    tag->setEditable(true);
    tag->addItems({"", "Player", "Enemy", "Coin", "Ground", "Goal", "Bullet", "MainCamera"});
    tag->setCurrentText(go->tag);
    auto* layer = new QComboBox;
    for (int i = 0; i < Project::kLayers; ++i)
        layer->addItem(QString("%1: %2").arg(i).arg(m_win->project()->layerNames[i]));
    layer->setCurrentIndex(std::clamp(go->layer, 0, Project::kLayers - 1));
    layer->setToolTip("碰撞圖層：在 Project Settings 的 Collision Matrix 設定哪些圖層會互相碰撞");
    auto* tagRow = new QHBoxLayout;
    tagRow->addWidget(tag, 1);
    tagRow->addWidget(new QLabel("Layer"));
    tagRow->addWidget(layer, 1);
    form->addRow("Tag", tagRow);
    auto* idLabel = new QLabel(QString("ID %1").arg(go->id));
    idLabel->setStyleSheet("color:#777;");
    form->addRow("", idLabel);

    // Prefab 列
    if (!go->prefab.isEmpty()) {
        auto* pf = new QWidget;
        auto* h = new QHBoxLayout(pf);
        h->setContentsMargins(0, 0, 0, 0);
        auto* lbl = new QLabel("🧊 " + go->prefab);
        lbl->setStyleSheet("color:#7cb8ff;");
        lbl->setToolTip("這個物件是 Prefab 的實例");
        h->addWidget(lbl, 1);
        if (!m_win->isPlaying()) {
            auto* apply = new QPushButton("Apply");
            apply->setToolTip("把目前的修改存回 Prefab，並更新場景中所有同一個 Prefab 的物件");
            auto* revert = new QPushButton("Revert");
            revert->setToolTip("放棄修改，恢復成 Prefab 的內容（保留位置）");
            auto* unpack = new QPushButton("Unpack");
            unpack->setToolTip("解除與 Prefab 的連結，變成一般物件");
            for (QPushButton* b : {apply, revert, unpack}) {
                b->setMaximumWidth(64);
                h->addWidget(b);
            }
            connect(apply, &QPushButton::clicked, this, [this, id] { m_win->applyPrefab(id); });
            connect(revert, &QPushButton::clicked, this, [this, id] { m_win->revertPrefab(id); });
            connect(unpack, &QPushButton::clicked, this, [this, id] { m_win->unpackPrefab(id); });
        }
        form->addRow("Prefab", pf);
    } else if (!m_win->isPlaying()) {
        auto* make = new QPushButton("🧊 存成 Prefab…");
        make->setToolTip("把這個物件（含子物件）存成可重複使用的 Prefab");
        connect(make, &QPushButton::clicked, this, [this, id] { m_win->createPrefabFrom(id); });
        form->addRow("", make);
    }

    connect(active, &QCheckBox::toggled, this, [this, id](bool on) {
        m_win->modify(on ? "Activate" : "Deactivate", [this, id, on] {
            if (auto* g = m_win->scene()->findById(id)) g->active = on;
        }, {}, MainWindow::RefreshViews | MainWindow::RefreshHierarchy);
    });
    connect(name, &QLineEdit::editingFinished, this, [this, id, name] {
        QString n = name->text().trimmed();
        auto* g = m_win->scene()->findById(id);
        if (!g || n.isEmpty() || n == g->name)
            return;
        m_win->modify("Rename", [g, n] { g->name = n; }, {}, MainWindow::RefreshHierarchy);
    });
    connect(tag, &QComboBox::currentTextChanged, this, [this, id](const QString& t) {
        m_win->modify("Change Tag", [this, id, t] {
            if (auto* g = m_win->scene()->findById(id)) g->tag = t.trimmed();
        }, QString("%1/tag").arg(id), MainWindow::RefreshHierarchy);
    });
    connect(layer, &QComboBox::currentIndexChanged, this, [this, id](int index) {
        m_win->modify("Change Layer", [this, id, index] {
            if (auto* g = m_win->scene()->findById(id)) g->layer = index;
        }, QString("%1/layer").arg(id), MainWindow::RefreshViews);
    });
    m_refreshers << [this, id, layer] {
        if (GameObject* g = m_win->scene()->findById(id); g && layer->currentIndex() != g->layer) {
            QSignalBlocker block(layer);
            layer->setCurrentIndex(std::clamp(g->layer, 0, Project::kLayers - 1));
        }
    };
    m_refreshers << [this, id, active, name] {
        GameObject* g = m_win->scene()->findById(id);
        if (!g)
            return;
        QSignalBlocker b1(active);
        active->setChecked(g->active);
        if (!name->hasFocus() && name->text() != g->name) {
            QSignalBlocker b2(name);
            name->setText(g->name);
        }
    };
    return box;
}

QWidget* InspectorPanel::buildComponent(GameObject* go, Component* c)
{
    auto* frame = new QFrame;
    frame->setObjectName("componentBox");
    auto* v = new QVBoxLayout(frame);
    v->setContentsMargins(8, 6, 8, 8);
    v->setSpacing(4);
    quint64 id = go->id;
    int index = go->componentIndex(c);
    bool playing = m_win->isPlaying();

    // 標題列：[✓] 圖示 類型 ............ [⋮]
    auto* title = new QHBoxLayout;
    if (c->removable()) {
        auto* en = new QCheckBox;
        en->setChecked(c->enabled);
        connect(en, &QCheckBox::toggled, this, [this, id, index](bool on) {
            m_win->modify("Toggle Component", [this, id, index, on] {
                if (auto* comp = resolve(m_win, id, index)) comp->enabled = on;
            }, {}, MainWindow::RefreshViews);
        });
        title->addWidget(en);
    }
    QString typeLabel = c->typeName();
    if (auto* sc = dynamic_cast<ScriptComponent*>(c); sc && !sc->script.isEmpty())
        typeLabel += "  (" + sc->script.section('/', -1) + ")";
    auto* name = new QLabel(QString("%1 <b>%2</b>").arg(iconFor(c->typeName()), typeLabel.toHtmlEscaped()));
    title->addWidget(name, 1);
    if (c->removable() && !playing) {
        auto* menuBtn = new QToolButton;
        menuBtn->setText("⋮");
        menuBtn->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(menuBtn);
        menu->addAction("Move Up", this, [this, id, index] {
            m_win->modify("Move Component Up", [this, id, index] {
                auto* g = m_win->scene()->findById(id);
                if (g && index > 1) std::swap(g->components[size_t(index)], g->components[size_t(index - 1)]);
            });
        });
        menu->addAction("Move Down", this, [this, id, index] {
            m_win->modify("Move Component Down", [this, id, index] {
                auto* g = m_win->scene()->findById(id);
                if (g && index + 1 < int(g->components.size()))
                    std::swap(g->components[size_t(index)], g->components[size_t(index + 1)]);
            });
        });
        menu->addAction("Reset", this, [this, id, index] {
            m_win->modify("Reset Component", [this, id, index] {
                auto* comp = resolve(m_win, id, index);
                if (!comp) return;
                auto fresh = ComponentRegistry::create(comp->typeName());
                if (!fresh) return;
                fresh->gameObject = comp->gameObject;
                fresh->onAddedInEditor();
                comp->fromJson(fresh->toJson());
            });
        });
        menu->addSeparator();
        menu->addAction("Remove Component", this, [this, id, index] {
            m_win->modify("Remove Component", [this, id, index] {
                auto* g = m_win->scene()->findById(id);
                if (auto* comp = resolve(m_win, id, index)) g->removeComponent(comp);
            });
        });
        menuBtn->setMenu(menu);
        title->addWidget(menuBtn);
    }
    v->addLayout(title);

    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for (const Property& p : c->properties()) {
        if (!p.inspector)
            continue;
        QWidget* editor = buildEditor(go, c, p);
        if (auto* spin = qobject_cast<QDoubleSpinBox*>(editor))
            form->addRow(new ScrubLabel(p.label, spin), editor);
        else
            form->addRow(p.label, editor);
    }
    if (auto* sc = dynamic_cast<ScriptComponent*>(c); sc && !sc->script.isEmpty()) {
        auto* open = new QPushButton("開啟腳本");
        QString rel = sc->script;
        connect(open, &QPushButton::clicked, this, [this, rel] { m_win->openScript(m_win->project()->assetAbs(rel)); });
        form->addRow("", open);
    }
    if (auto* ps = dynamic_cast<ParticleSystem*>(c)) {
        auto* replay = new QPushButton("▶ 預覽 / 重新播放");
        connect(replay, &QPushButton::clicked, this, [this, id, index] {
            if (auto* p = dynamic_cast<ParticleSystem*>(resolve(m_win, id, index))) p->reset();
        });
        form->addRow("", replay);
        Q_UNUSED(ps);
    }
    if (auto* tm = dynamic_cast<Tilemap*>(c)) {
        auto* info = new QLabel(QString("%1 格").arg(tm->cells.size()));
        info->setStyleSheet("color:#999;");
        auto* row = new QHBoxLayout;
        auto* paint = new QPushButton("▦ 開始繪製");
        paint->setToolTip("打開 Tile Palette 並切換到筆刷（B）");
        auto* clear = new QPushButton("清除全部");
        row->addWidget(info, 1);
        row->addWidget(paint);
        row->addWidget(clear);
        form->addRow("Tiles", row);
        connect(paint, &QPushButton::clicked, this, [this] { m_win->showTilePalette(true); });
        connect(clear, &QPushButton::clicked, this, [this, id, index] {
            m_win->modify("Clear Tiles", [this, id, index] {
                if (auto* t = dynamic_cast<Tilemap*>(resolve(m_win, id, index)))
                    for (const QPoint& cell : t->cells.keys()) t->setTile(cell, -1);
            });
        });
        m_refreshers << [this, id, index, info] {
            if (auto* t = dynamic_cast<Tilemap*>(resolve(m_win, id, index)))
                info->setText(QString("%1 格").arg(t->cells.size()));
        };
    }
    v->addLayout(form);
    return frame;
}

QWidget* InspectorPanel::buildEditor(GameObject* go, Component* c, const Property& p)
{
    const quint64 id = go->id;
    const int index = go->componentIndex(c);
    const QString propName = p.name;
    const QString tag = tagFor(go, c, p.name);
    const QString undoText = "Edit " + c->typeName() + "." + p.label;
    MainWindow* w = m_win;
    auto apply = [w, id, index, propName, tag, undoText](const QVariant& value, int refresh = MainWindow::RefreshViews) {
        w->modify(undoText, [w, id, index, propName, value] {
            if (auto* comp = resolve(w, id, index)) comp->setProperty(propName, value);
        }, tag, refresh);
    };
    // 讀目前值（給 refreshValues 用）
    auto current = [w, id, index, propName]() -> QVariant {
        Component* comp = resolve(w, id, index);
        return comp ? comp->getProperty(propName) : QVariant();
    };
    QVariant value = p.get();

    switch (p.type) {
    case PropType::Float: {
        auto* s = makeSpin(value.toDouble(), p);
        connect(s, &QDoubleSpinBox::valueChanged, this, [apply](double d) { apply(d); });
        m_refreshers << [s, current] {
            QVariant v = current();
            if (v.isValid() && !s->hasFocus() && std::abs(s->value() - v.toDouble()) > 1e-9) {
                QSignalBlocker b(s);
                s->setValue(v.toDouble());
            }
        };
        return s;
    }
    case PropType::Int: {
        auto* s = new QSpinBox;
        s->setRange(int(std::max(p.minimum, -1e9)), int(std::min(p.maximum, 1e9)));
        s->setValue(value.toInt());
        s->setKeyboardTracking(false);
        connect(s, &QSpinBox::valueChanged, this, [apply](int i) { apply(i); });
        m_refreshers << [s, current] {
            QVariant v = current();
            if (v.isValid() && !s->hasFocus() && s->value() != v.toInt()) {
                QSignalBlocker b(s);
                s->setValue(v.toInt());
            }
        };
        return s;
    }
    case PropType::Bool: {
        auto* cb = new QCheckBox;
        cb->setChecked(value.toBool());
        connect(cb, &QCheckBox::toggled, this, [apply](bool b) { apply(b); });
        m_refreshers << [cb, current] {
            QVariant v = current();
            if (v.isValid() && cb->isChecked() != v.toBool()) {
                QSignalBlocker b(cb);
                cb->setChecked(v.toBool());
            }
        };
        return cb;
    }
    case PropType::String: {
        auto* le = new QLineEdit(value.toString());
        connect(le, &QLineEdit::editingFinished, this, [apply, le, current] {
            if (le->text() != current().toString())
                apply(le->text());
        });
        m_refreshers << [le, current] {
            QVariant v = current();
            if (v.isValid() && !le->hasFocus() && le->text() != v.toString()) {
                QSignalBlocker b(le);
                le->setText(v.toString());
            }
        };
        return le;
    }
    case PropType::Color: {
        auto* b = new QPushButton;
        setColorButton(b, value.value<QColor>());
        connect(b, &QPushButton::clicked, this, [this, b, apply, current] {
            QColor cur = current().value<QColor>();
            QColor chosen = QColorDialog::getColor(cur, this, "選擇顏色", QColorDialog::ShowAlphaChannel);
            if (!chosen.isValid()) return;
            setColorButton(b, chosen);
            apply(QVariant::fromValue(chosen));
        });
        m_refreshers << [b, current] {
            QVariant v = current();
            if (v.isValid())
                setColorButton(b, v.value<QColor>());
        };
        return b;
    }
    case PropType::Vec2: {
        auto* box = new QWidget;
        auto* h = new QHBoxLayout(box);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(4);
        QPointF pt = value.toPointF();
        auto* sx = makeSpin(pt.x(), p);
        auto* sy = makeSpin(pt.y(), p);
        auto* lx = new ScrubLabel("X", sx);
        auto* ly = new ScrubLabel("Y", sy);
        lx->setStyleSheet("color:#e06c6c;");
        ly->setStyleSheet("color:#7ccf7c;");
        h->addWidget(lx);
        h->addWidget(sx, 1);
        h->addWidget(ly);
        h->addWidget(sy, 1);
        auto push = [apply, sx, sy] { apply(QPointF(sx->value(), sy->value())); };
        connect(sx, &QDoubleSpinBox::valueChanged, this, push);
        connect(sy, &QDoubleSpinBox::valueChanged, this, push);
        m_refreshers << [sx, sy, current] {
            QVariant v = current();
            if (!v.isValid() || sx->hasFocus() || sy->hasFocus())
                return;
            QPointF p2 = v.toPointF();
            QSignalBlocker b1(sx), b2(sy);
            if (std::abs(sx->value() - p2.x()) > 1e-9) sx->setValue(p2.x());
            if (std::abs(sy->value() - p2.y()) > 1e-9) sy->setValue(p2.y());
        };
        return box;
    }
    case PropType::Enum: {
        auto* cb = new QComboBox;
        cb->addItems(p.enumNames);
        cb->setCurrentIndex(value.toInt());
        connect(cb, &QComboBox::currentIndexChanged, this, [apply](int i) { apply(i); });
        m_refreshers << [cb, current] {
            QVariant v = current();
            if (v.isValid() && cb->currentIndex() != v.toInt()) {
                QSignalBlocker b(cb);
                cb->setCurrentIndex(v.toInt());
            }
        };
        return cb;
    }
    case PropType::Asset: {
        auto* cb = new QComboBox;
        cb->addItem("(None)", QString());
        for (const QString& a : m_win->project()->assets(p.assetKind))
            cb->addItem(a, a);
        int found = cb->findData(value.toString());
        if (found < 0 && !value.toString().isEmpty()) {
            cb->addItem(value.toString() + "（遺失）", value.toString());
            found = cb->count() - 1;
        }
        cb->setCurrentIndex(std::max(0, found));
        bool isScript = p.assetKind == "script";
        connect(cb, &QComboBox::currentIndexChanged, this, [apply, cb, isScript](int) {
            // 換腳本會改變公開欄位 → 需要重建 Inspector
            apply(cb->currentData(), isScript ? int(MainWindow::RefreshAll) : int(MainWindow::RefreshViews));
        });
        return cb;
    }
    }
    return new QLabel("?");
}

QWidget* InspectorPanel::buildAddButton(GameObject* go)
{
    auto* btn = new QPushButton("Add Component");
    btn->setMinimumHeight(30);
    auto* menu = new QMenu(btn);
    quint64 id = go->id;
    const QList<QPair<QString, QStringList>> groups = {
        {"Rendering", {"SpriteRenderer", "SpriteAnimator", "TextRenderer", "Tilemap", "ParticleSystem", "Camera"}},
        {"Lighting", {"Light2D"}},
        {"Physics", {"Rigidbody2D", "BoxCollider2D", "CircleCollider2D"}},
        {"UI", {"UIButton"}},
        {"Audio", {"AudioSource"}},
    };
    QStringList listed;
    for (const auto& g : groups) {
        QMenu* sub = menu->addMenu(g.first);
        for (const QString& type : g.second) {
            listed << type;
            sub->addAction(QString("%1  %2").arg(iconFor(type), type), this, [this, id, type] {
                m_win->modify("Add " + type, [this, id, type] {
                    auto* gobj = m_win->scene()->findById(id);
                    if (!gobj) return;
                    if (Component* c = gobj->addComponent(type))
                        c->onAddedInEditor();
                });
            });
        }
    }
    for (const QString& type : ComponentRegistry::addableTypes()) {   // 之後新增的元件也會出現
        if (type == "Script" || listed.contains(type))
            continue;
        menu->addAction(type, this, [this, id, type] {
            m_win->modify("Add " + type, [this, id, type] {
                if (auto* gobj = m_win->scene()->findById(id))
                    if (Component* c = gobj->addComponent(type)) c->onAddedInEditor();
            });
        });
    }
    QMenu* scripts = menu->addMenu("📜 Script");
    for (const QString& s : m_win->project()->assets("script")) {
        scripts->addAction(s, this, [this, id, s] {
            if (auto* g = m_win->scene()->findById(id)) m_win->addScriptTo(g, s);
        });
    }
    scripts->addSeparator();
    scripts->addAction("New Script…", this, [this, id] {
        QString rel = m_win->newScriptAsset();
        if (rel.isEmpty()) return;
        if (auto* g = m_win->scene()->findById(id)) m_win->addScriptTo(g, rel);
        m_win->openScript(m_win->project()->assetAbs(rel));
    });
    btn->setMenu(menu);
    return btn;
}
