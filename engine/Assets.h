#pragma once
// Assets —— 圖片快取
#include <QPixmap>
#include <QString>

namespace Assets {
QPixmap image(const QString& relPath);   // 相對於目前專案的 assets/
void clearCache();
}
