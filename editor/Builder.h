#pragma once
// Builder —— 把專案打包成可獨立執行的遊戲
//   1. 複製 QtMiniPlayer（.app / .exe）並改名
//   2. 把 project.json、scenes/、assets/ 複製到 game/ 資料夾
//   3. 執行 macdeployqt / windeployqt，把 Qt 函式庫一起放進去
#include <QString>
#include <functional>

class Project;

class Builder {
public:
    using LogFn = std::function<void(const QString&)>;
    static QString playerExecutable();
    // 成功時回傳輸出物路徑（.app 或 .exe），失敗回傳空字串
    static QString build(const Project& project, const QString& outDir, const LogFn& log);
    static void launch(const QString& output);

private:
    static bool copyDir(const QString& from, const QString& to);
    static int run(const QString& program, const QStringList& args, const LogFn& log);
    static QString qtBinDir();
};
