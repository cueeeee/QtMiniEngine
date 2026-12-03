#pragma once
// AssetIconProvider —— Project 面板的檔案圖示：圖片顯示縮圖，腳本 / 場景 / Prefab / 音效用彩色標籤
#include <QFileIconProvider>
#include <QHash>

class AssetIconProvider : public QFileIconProvider {
public:
    QIcon icon(const QFileInfo& info) const override;
    QIcon icon(IconType type) const override { return QFileIconProvider::icon(type); }
    void clear() { m_thumbs.clear(); }

private:
    mutable QHash<QString, QIcon> m_thumbs;
};
