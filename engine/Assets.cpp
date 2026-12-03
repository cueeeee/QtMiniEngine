#include "Assets.h"
#include "Project.h"
#include <QHash>

namespace {
QHash<QString, QPixmap>& cache()
{
    static QHash<QString, QPixmap> c;
    return c;
}
}

QPixmap Assets::image(const QString& relPath)
{
    if (relPath.isEmpty() || !Project::current())
        return QPixmap();
    QString abs = Project::current()->assetAbs(relPath);
    auto it = cache().find(abs);
    if (it != cache().end())
        return *it;
    QPixmap pm(abs);
    cache().insert(abs, pm);
    return pm;
}

void Assets::clearCache() { cache().clear(); }
