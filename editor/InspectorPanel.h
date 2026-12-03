#pragma once
// InspectorPanel —— 依照元件的 Property 反射自動產生編輯欄位
//   rebuild()      ：物件或元件結構改變時整個重建
//   refreshValues()：只更新數值（拖曳物件、Play 模式即時顯示），不打斷正在輸入的欄位
#include <QLabel>
#include <QScrollArea>
#include <functional>

class MainWindow;
class GameObject;
class Component;
struct Property;
class QDoubleSpinBox;
class QVBoxLayout;

// 像 Unity 一樣：在欄位名稱上左右拖曳就能調整數值
class ScrubLabel : public QLabel {
public:
    ScrubLabel(const QString& text, QDoubleSpinBox* target, QWidget* parent = nullptr);

protected:
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    QDoubleSpinBox* m_target;
    double m_lastX = 0;
    bool m_dragging = false;
};

class InspectorPanel : public QScrollArea {
    Q_OBJECT
public:
    explicit InspectorPanel(MainWindow* win);
    void rebuild(GameObject* go);
    void refreshValues();
    quint64 shownId() const { return m_shownId; }

private:
    QWidget* buildHeader(GameObject* go);
    QWidget* buildComponent(GameObject* go, Component* c);
    QWidget* buildEditor(GameObject* go, Component* c, const Property& p);
    QWidget* buildAddButton(GameObject* go);
    QString tagFor(GameObject* go, Component* c, const QString& prop) const;

    MainWindow* m_win;
    quint64 m_shownId = 0;
    QList<std::function<void()>> m_refreshers;
};
