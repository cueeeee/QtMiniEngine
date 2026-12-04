#include "TilePalette.h"
#include "Assets.h"
#include "MainWindow.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

// ------------------------------------------------------------------ TileGrid
TileGrid::TileGrid(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(false);
}

void TileGrid::setSheet(const QPixmap& sheet, int tileW, int tileH)
{
    m_sheet = sheet;
    m_tw = std::max(1, tileW);
    m_th = std::max(1, tileH);
    updateGeometry();
    resize(sizeHint());
    update();
}

void TileGrid::setSelected(int tile)
{
    m_selected = tile;
    update();
}

void TileGrid::setZoom(double z)
{
    m_zoom = z;
    updateGeometry();
    resize(sizeHint());
    update();
}

QSize TileGrid::sizeHint() const
{
    if (m_sheet.isNull())
        return QSize(200, 80);
    return QSize(int(m_sheet.width() * m_zoom) + 1, int(m_sheet.height() * m_zoom) + 1);
}

void TileGrid::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(35, 35, 38));
    if (m_sheet.isNull()) {
        p.setPen(QColor(140, 140, 140));
        p.drawText(rect(), Qt::AlignCenter, "Tilemap 還沒有設定 Tileset 圖片");
        return;
    }
    // 棋盤格背景（顯示透明區域）
    for (int y = 0; y < height(); y += 8)
        for (int x = 0; x < width(); x += 8)
            if (((x + y) / 8) % 2)
                p.fillRect(x, y, 8, 8, QColor(48, 48, 52));
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawPixmap(QRectF(0, 0, m_sheet.width() * m_zoom, m_sheet.height() * m_zoom), m_sheet, m_sheet.rect());
    int cols = std::max(1, m_sheet.width() / m_tw), rows = std::max(1, m_sheet.height() / m_th);
    p.setPen(QColor(0, 0, 0, 90));
    for (int c = 0; c <= cols; ++c)
        p.drawLine(QPointF(c * m_tw * m_zoom, 0), QPointF(c * m_tw * m_zoom, rows * m_th * m_zoom));
    for (int r = 0; r <= rows; ++r)
        p.drawLine(QPointF(0, r * m_th * m_zoom), QPointF(cols * m_tw * m_zoom, r * m_th * m_zoom));
    if (m_selected >= 0) {
        QRectF sel((m_selected % cols) * m_tw * m_zoom, (m_selected / cols) * m_th * m_zoom, m_tw * m_zoom, m_th * m_zoom);
        p.setPen(QPen(QColor(255, 170, 40), 3));
        p.setBrush(Qt::NoBrush);
        p.drawRect(sel.adjusted(1, 1, -1, -1));
    }
}

void TileGrid::mousePressEvent(QMouseEvent* e)
{
    if (m_sheet.isNull())
        return;
    int cols = std::max(1, m_sheet.width() / m_tw), rows = std::max(1, m_sheet.height() / m_th);
    int c = int(e->position().x() / (m_tw * m_zoom));
    int r = int(e->position().y() / (m_th * m_zoom));
    if (c < 0 || r < 0 || c >= cols || r >= rows)
        return;
    setSelected(r * cols + c);
    emit tileClicked(m_selected);
}

// ------------------------------------------------------------------ TilePalette
TilePalette::TilePalette(MainWindow* win) : m_win(win)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    auto* bar = new QHBoxLayout;
    m_tools = new QButtonGroup(this);
    m_tools->setExclusive(true);
    const struct {
        const char* label;
        const char* tip;
        Mode mode;
    } tools[] = {{"選取", "關閉繪製，回到一般選取（W）", Off},
                 {"筆刷", "畫單一格子，可拖曳連續繪製（B）", Paint},
                 {"矩形", "拖曳出矩形範圍一次填滿（U）", Rect},
                 {"橡皮擦", "清除格子（X），也可以按住 Shift 用筆刷擦除", Erase}};
    for (const auto& t : tools) {
        auto* b = new QToolButton;
        b->setText(t.label);
        b->setToolTip(t.tip);
        b->setCheckable(true);
        b->setMinimumWidth(56);
        m_tools->addButton(b, t.mode);
        bar->addWidget(b);
    }
    m_tools->button(Off)->setChecked(true);
    bar->addStretch();
    bar->addWidget(new QLabel("縮放"));
    m_zoom = new QSlider(Qt::Horizontal);
    m_zoom->setRange(1, 6);
    m_zoom->setValue(2);
    m_zoom->setMaximumWidth(90);
    bar->addWidget(m_zoom);
    lay->addLayout(bar);

    m_info = new QLabel;
    m_info->setWordWrap(true);
    m_info->setStyleSheet("color:#aaa;");
    lay->addWidget(m_info);

    m_grid = new TileGrid;
    auto* scroll = new QScrollArea;
    scroll->setWidget(m_grid);
    scroll->setWidgetResizable(false);
    lay->addWidget(scroll, 1);

    connect(m_tools, &QButtonGroup::idClicked, this, [this](int id) { setMode(Mode(id)); });
    connect(m_grid, &TileGrid::tileClicked, this, [this](int) {
        if (m_mode == Off || m_mode == Erase)
            setMode(Paint);   // 點選 tile 就直接進入筆刷模式
        emit changed();
    });
    connect(m_zoom, &QSlider::valueChanged, this, [this](int v) { m_grid->setZoom(v); });
    setTarget(nullptr);
}

Tilemap* TilePalette::target() const
{
    GameObject* go = m_targetId ? m_win->scene()->findById(m_targetId) : nullptr;
    return go ? go->get<Tilemap>() : nullptr;
}

void TilePalette::setTarget(GameObject* go)
{
    m_targetId = (go && go->get<Tilemap>()) ? go->id : 0;
    refreshSheet();
}

void TilePalette::refreshSheet()
{
    Tilemap* tm = target();
    for (QAbstractButton* b : m_tools->buttons())
        b->setEnabled(tm != nullptr);
    if (!tm) {
        m_grid->setSheet(QPixmap(), 32, 32);
        m_info->setText("在 Hierarchy 選取一個有 Tilemap 元件的物件，就可以在 Scene 視窗中繪製。");
        if (m_mode != Off)
            setMode(Off);
        return;
    }
    QPixmap sheet = Assets::image(tm->tileset);
    m_grid->setSheet(sheet, tm->tileWidth, tm->tileHeight);
    m_info->setText(QString("%1：%2 格　|　點選 tile 後在 Scene 中左鍵繪製，Ctrl/⌘+點擊 = 滴管，Shift+筆刷 = 擦除")
                        .arg(tm->gameObject->name)
                        .arg(tm->cells.size()));
}

void TilePalette::setMode(Mode m)
{
    m_mode = target() ? m : Off;
    if (auto* b = m_tools->button(m_mode))
        b->setChecked(true);
    emit changed();
}

int TilePalette::tile() const { return m_grid->selected(); }

void TilePalette::setTile(int t)
{
    m_grid->setSelected(t);
    emit changed();
}
