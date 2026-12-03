#include "AssetIcons.h"
#include "Project.h"
#include <QDateTime>
#include <QFileInfo>
#include <QPainter>
#include <QPixmap>

static QIcon badge(const QString& text, const QColor& color)
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawRoundedRect(QRectF(2, 4, 28, 24), 5, 5);
    QFont f;
    f.setBold(true);
    f.setPixelSize(text.size() > 2 ? 9 : 12);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 4, 32, 24), Qt::AlignCenter, text);
    return QIcon(pm);
}

QIcon AssetIconProvider::icon(const QFileInfo& info) const
{
    if (info.isDir())
        return QFileIconProvider::icon(info);
    QString kind = Project::kindOf(info.filePath());
    if (kind == "image") {
        QString key = info.absoluteFilePath() + QString::number(info.lastModified().toMSecsSinceEpoch());
        auto it = m_thumbs.find(key);
        if (it != m_thumbs.end())
            return *it;
        QPixmap src(info.absoluteFilePath());
        QPixmap thumb(32, 32);
        thumb.fill(Qt::transparent);
        if (!src.isNull()) {
            QPainter p(&thumb);
            QPixmap s = src.scaled(30, 30, Qt::KeepAspectRatio, Qt::FastTransformation);
            p.drawPixmap((32 - s.width()) / 2, (32 - s.height()) / 2, s);
        }
        QIcon ic(thumb);
        m_thumbs.insert(key, ic);
        return ic;
    }
    static const QIcon js = badge("JS", QColor(200, 160, 30));
    static const QIcon scene = badge("🎬", QColor(70, 90, 140));
    static const QIcon prefab = badge("🧊", QColor(40, 120, 200));
    static const QIcon audio = badge("♪", QColor(150, 70, 170));
    static const QIcon json = badge("{ }", QColor(90, 90, 90));
    if (kind == "script") return js;
    if (kind == "scene") return scene;
    if (kind == "prefab") return prefab;
    if (kind == "audio") return audio;
    if (info.suffix() == "json") return json;
    return QFileIconProvider::icon(info);
}
