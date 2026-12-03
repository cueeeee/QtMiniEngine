#include "HierarchyPanel.h"
#include "Scene.h"
#include <QDropEvent>
#include <QHeaderView>
#include <QLineEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <functional>

static quint64 itemId(QTreeWidgetItem* item)
{
    return item ? item->data(0, Qt::UserRole).toULongLong() : 0;
}

void HierarchyTree::dropEvent(QDropEvent* e)
{
    QTreeWidgetItem* dragged = currentItem();
    if (!dragged) {
        e->ignore();
        return;
    }
    QTreeWidgetItem* target = itemAt(e->position().toPoint());
    quint64 id = itemId(dragged);
    quint64 parentId = 0;
    int index = -1;
    DropIndicatorPosition pos = dropIndicatorPosition();
    if (!target || pos == OnViewport) {
        parentId = 0;
    } else if (pos == OnItem) {
        parentId = itemId(target);
    } else {
        QTreeWidgetItem* p = target->parent();
        parentId = itemId(p);
        int i = p ? p->indexOfChild(target) : indexOfTopLevelItem(target);
        index = (pos == AboveItem) ? i : i + 1;
    }
    e->setDropAction(Qt::IgnoreAction);
    e->accept();
    // 不讓 QTreeWidget 自己搬動項目；交給場景處理後重建樹
    QTimer::singleShot(0, this, [this, id, parentId, index] { emit moveRequested(id, parentId, index); });
}

HierarchyPanel::HierarchyPanel(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(2);
    m_search = new QLineEdit;
    m_search->setPlaceholderText("🔍 搜尋物件名稱 / tag…");
    m_search->setClearButtonEnabled(true);
    lay->addWidget(m_search);
    connect(m_search, &QLineEdit::textChanged, this, &HierarchyPanel::applyFilter);
    m_tree = new HierarchyTree(this);
    m_tree->setHeaderHidden(true);
    m_tree->setDragDropMode(QAbstractItemView::InternalMove);
    m_tree->setDefaultDropAction(Qt::MoveAction);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setIndentation(16);
    lay->addWidget(m_tree);

    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* cur) {
        if (!m_building)
            emit selectionChanged(itemId(cur));
    });
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) {
        if (m_building)
            return;
        quint64 id = itemId(item);
        QString name = item->text(0).trimmed();
        QTimer::singleShot(0, this, [this, id, name] { emit renameRequested(id, name); });
    });
    connect(m_tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem* i) {
        if (!m_building) m_collapsed.insert(itemId(i));
    });
    connect(m_tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem* i) {
        if (!m_building) m_collapsed.remove(itemId(i));
    });
    connect(m_tree, &HierarchyTree::moveRequested, this, &HierarchyPanel::moveRequested);
    connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) {
        if (QTreeWidgetItem* it = m_tree->itemAt(p))
            m_tree->setCurrentItem(it);
        else
            m_tree->setCurrentItem(nullptr);
        emit contextMenuRequested(m_tree->viewport()->mapToGlobal(p));
    });
}

void HierarchyPanel::rebuild(Scene* scene, quint64 selected)
{
    m_building = true;
    m_tree->clear();
    std::function<void(GameObject*, QTreeWidgetItem*)> add = [&](GameObject* go, QTreeWidgetItem* parent) {
        auto* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(m_tree);
        item->setText(0, go->name);
        item->setData(0, Qt::UserRole, QVariant::fromValue<quint64>(go->id));
        item->setFlags(item->flags() | Qt::ItemIsEditable | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled);
        if (!go->prefab.isEmpty())
            item->setForeground(0, go->activeInHierarchy() ? QColor(124, 184, 255) : QColor(70, 100, 140));
        else if (!go->activeInHierarchy())
            item->setForeground(0, QColor(120, 120, 120));
        item->setData(0, Qt::UserRole + 1, go->tag);
        QString tip = go->tag.isEmpty() ? go->name : go->name + "  [tag: " + go->tag + "]";
        item->setToolTip(0, tip);
        for (GameObject* c : go->children)
            add(c, item);
        item->setExpanded(!m_collapsed.contains(go->id));
    };
    for (GameObject* r : scene->roots())
        add(r, nullptr);
    if (QTreeWidgetItem* it = findItem(selected))
        m_tree->setCurrentItem(it);
    applyFilter();
    m_building = false;
}

void HierarchyPanel::applyFilter()
{
    QString f = m_search->text().trimmed();
    std::function<bool(QTreeWidgetItem*)> visit = [&](QTreeWidgetItem* item) {
        bool any = false;
        for (int i = 0; i < item->childCount(); ++i)
            any = visit(item->child(i)) || any;
        bool self = f.isEmpty() || item->text(0).contains(f, Qt::CaseInsensitive) ||
                    item->data(0, Qt::UserRole + 1).toString().contains(f, Qt::CaseInsensitive);
        item->setHidden(!(self || any));
        if (!f.isEmpty() && any)
            item->setExpanded(true);
        return self || any;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        visit(m_tree->topLevelItem(i));
}

void HierarchyPanel::setStructureEditable(bool on)
{
    m_tree->setDragDropMode(on ? QAbstractItemView::InternalMove : QAbstractItemView::NoDragDrop);
}

QString HierarchyPanel::signature(Scene* scene)
{
    QString sig;
    for (GameObject* go : scene->allInOrder())
        sig += QString("%1:%2:%3:%4;").arg(go->id).arg(go->parent ? go->parent->id : 0).arg(go->name).arg(go->activeInHierarchy());
    return sig;
}

QTreeWidgetItem* HierarchyPanel::findItem(quint64 id) const
{
    if (id == 0)
        return nullptr;
    QTreeWidgetItemIterator it(m_tree);
    while (*it) {
        if (itemId(*it) == id)
            return *it;
        ++it;
    }
    return nullptr;
}

void HierarchyPanel::setSelected(quint64 id)
{
    m_building = true;
    QTreeWidgetItem* it = findItem(id);
    m_tree->setCurrentItem(it);
    if (it)
        m_tree->scrollToItem(it);
    else
        m_tree->clearSelection();
    m_building = false;
}

void HierarchyPanel::editName(quint64 id)
{
    if (QTreeWidgetItem* it = findItem(id))
        m_tree->editItem(it);
}
