#pragma once
// HierarchyPanel —— 場景物件樹，可拖曳改變父子關係與順序、雙擊改名
#include <QSet>
#include <QTreeWidget>
#include <QWidget>

class Scene;
class GameObject;

class HierarchyTree : public QTreeWidget {
    Q_OBJECT
public:
    using QTreeWidget::QTreeWidget;
signals:
    void moveRequested(quint64 id, quint64 parentId, int index);

protected:
    void dropEvent(QDropEvent* e) override;
};

class HierarchyPanel : public QWidget {
    Q_OBJECT
public:
    explicit HierarchyPanel(QWidget* parent = nullptr);
    void rebuild(Scene* scene, quint64 selected);
    void setSelected(quint64 id);
    void editName(quint64 id);
    void setStructureEditable(bool on);          // Play 模式時關掉拖曳
    static QString signature(Scene* scene);      // 場景結構指紋（判斷要不要重建）

signals:
    void selectionChanged(quint64 id);
    void renameRequested(quint64 id, const QString& name);
    void moveRequested(quint64 id, quint64 parentId, int index);
    void contextMenuRequested(const QPoint& globalPos);

private:
    QTreeWidgetItem* findItem(quint64 id) const;
    void applyFilter();
    HierarchyTree* m_tree;
    class QLineEdit* m_search;
    bool m_building = false;
    QSet<quint64> m_collapsed;
};
