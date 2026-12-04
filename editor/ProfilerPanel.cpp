#include "ProfilerPanel.h"
#include "GameRuntime.h"
#include <QPainter>
#include <QPainterPath>

namespace {
struct Series {
    const char* name;
    QColor color;
    double FrameStats::*field;
};
const Series kSeries[] = {
    {"Update", QColor(90, 170, 255), &FrameStats::updateMs},
    {"Physics", QColor(255, 170, 60), &FrameStats::physicsMs},
    {"LateUpdate", QColor(180, 120, 255), &FrameStats::lateMs},
    {"Other", QColor(140, 140, 140), &FrameStats::otherMs},
    {"Render", QColor(90, 210, 120), &FrameStats::renderMs},
};
}

ProfilerPanel::ProfilerPanel(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(120);
    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void ProfilerPanel::setRuntime(GameRuntime* rt)
{
    m_rt = rt;
    if (rt)
        m_timer.start();
    else
        m_timer.stop();
    update();
}

void ProfilerPanel::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(30, 30, 33));
    p.setPen(QColor(150, 150, 150));
    if (!m_rt || m_rt->stats().isEmpty()) {
        p.drawText(rect(), Qt::AlignCenter, "按 Play 開始後，這裡會顯示每一幀的耗時（毫秒）");
        return;
    }
    const QList<FrameStats>& st = m_rt->stats();
    const int legendW = 170;
    QRectF chart(8, 8, width() - legendW - 16, height() - 16);

    // 縱軸上限：取最近資料的最大值，至少 16.7ms（60 FPS 的預算線）
    double maxMs = 16.7;
    for (const FrameStats& f : st)
        maxMs = std::max(maxMs, f.totalMs());
    maxMs = std::ceil(maxMs / 5.0) * 5.0;

    p.setPen(QColor(55, 55, 60));
    for (int i = 0; i <= 4; ++i) {
        double y = chart.bottom() - chart.height() * i / 4.0;
        p.drawLine(QPointF(chart.left(), y), QPointF(chart.right(), y));
    }
    auto yOf = [&](double ms) { return chart.bottom() - chart.height() * std::min(ms, maxMs) / maxMs; };

    // 堆疊面積圖（最新的在最右邊）
    int n = int(st.size());
    double step = chart.width() / std::max(1, 299);
    double x0 = chart.right() - (n - 1) * step;
    QVector<double> base(n, 0.0);
    p.setRenderHint(QPainter::Antialiasing);
    for (const Series& s : kSeries) {
        QPainterPath path;
        path.moveTo(x0, yOf(base[0]));
        QVector<double> top(n);
        for (int i = 0; i < n; ++i) {
            top[i] = base[i] + st[i].*(s.field);
            path.lineTo(x0 + i * step, yOf(top[i]));
        }
        for (int i = n - 1; i >= 0; --i)
            path.lineTo(x0 + i * step, yOf(base[i]));
        path.closeSubpath();
        QColor fill = s.color;
        fill.setAlpha(170);
        p.fillPath(path, fill);
        base = top;
    }
    // 60 FPS 預算線
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QPen(QColor(255, 90, 90, 200), 1, Qt::DashLine));
    double budget = yOf(1000.0 / 60.0);
    p.drawLine(QPointF(chart.left(), budget), QPointF(chart.right(), budget));
    p.setPen(QColor(255, 120, 120));
    p.drawText(QPointF(chart.left() + 4, budget - 3), "16.7 ms (60 FPS)");
    p.setPen(QColor(150, 150, 150));
    p.drawText(QPointF(chart.left() + 4, chart.top() + 12), QString("%1 ms").arg(maxMs, 0, 'f', 0));

    // 圖例：最近 30 幀平均
    int count = std::min(30, n);
    double avg[5] = {};
    for (int i = n - count; i < n; ++i)
        for (int k = 0; k < 5; ++k)
            avg[k] += st[i].*(kSeries[k].field) / count;
    double total = 0;
    for (double a : avg)
        total += a;
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.95);
    p.setFont(f);
    double lx = width() - legendW, ly = 18;
    for (int k = 0; k < 5; ++k) {
        p.fillRect(QRectF(lx, ly - 9, 10, 10), kSeries[k].color);
        p.setPen(QColor(210, 210, 210));
        p.drawText(QPointF(lx + 16, ly), QString("%1  %2 ms").arg(kSeries[k].name).arg(avg[k], 0, 'f', 2));
        ly += 17;
    }
    p.setPen(QColor(255, 255, 255));
    p.drawText(QPointF(lx, ly + 4), QString("Total  %1 ms").arg(total, 0, 'f', 2));
    p.setPen(QColor(160, 160, 160));
    p.drawText(QPointF(lx, ly + 22),
               QString("%1 objects / %2 scripts").arg(st.last().objects).arg(st.last().scripts));
}
