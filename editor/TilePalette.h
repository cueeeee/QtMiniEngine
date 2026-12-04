#pragma once
// TilePalette —— 選擇 tile 並在 Scene 視窗中繪製 Tilemap（筆刷 / 矩形 / 橡皮擦 / 滴管）
#include <QWidget>

class MainWindow;
class GameObject;
class Tilemap;
class QLabel;
class QToolButton;
class QButtonGroup;
class QSlider;

class TileGrid : public QWidget {
    Q_OBJECT
public:
    explicit TileGrid(QWidget* parent = nullptr);
    void setSheet(const QPixmap& sheet, int tileW, int tileH);
    void setSelected(int tile);
    void setZoom(double z);
    int selected() const { return m_selected; }
    QSize sizeHint() const override;

signals:
    void tileClicked(int tile);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

private:
    QPixmap m_sheet;
    int m_tw = 32, m_th = 32;
    int m_selected = 0;
    double m_zoom = 2.0;
};

class TilePalette : public QWidget {
    Q_OBJECT
public:
    enum Mode { Off, Paint, Rect, Erase };

    explicit TilePalette(MainWindow* win);
    void setTarget(GameObject* go);          // 選取的物件（有 Tilemap 才能畫）
    Tilemap* target() const;
    Mode mode() const { return m_mode; }
    void setMode(Mode m);
    int tile() const;
    void setTile(int t);
    bool active() const { return m_mode != Off && target(); }
    void refresh() { refreshSheet(); }

signals:
    void changed();

private:
    void refreshSheet();

    MainWindow* m_win;
    quint64 m_targetId = 0;
    Mode m_mode = Off;
    QLabel* m_info;
    TileGrid* m_grid;
    QButtonGroup* m_tools;
    QSlider* m_zoom;
};
