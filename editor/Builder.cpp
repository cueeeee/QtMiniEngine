#include "Builder.h"
#include "Project.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QUrl>

QString Builder::playerExecutable()
{
#ifdef QME_PLAYER_BUILD_PATH
    if (QFileInfo::exists(QStringLiteral(QME_PLAYER_BUILD_PATH)))
        return QStringLiteral(QME_PLAYER_BUILD_PATH);
#endif
    QDir appDir(QCoreApplication::applicationDirPath());
    QStringList candidates = {
#if defined(Q_OS_MACOS)
        appDir.filePath("../../../QtMiniPlayer.app/Contents/MacOS/QtMiniPlayer"),
#elif defined(Q_OS_WIN)
        appDir.filePath("QtMiniPlayer.exe"),
#else
        appDir.filePath("QtMiniPlayer"),
#endif
    };
    for (const QString& c : candidates)
        if (QFileInfo::exists(c))
            return QFileInfo(c).absoluteFilePath();
    return QString();
}

QString Builder::qtBinDir()
{
#ifdef QME_QT_BIN_DIR
    if (QDir(QStringLiteral(QME_QT_BIN_DIR)).exists())
        return QStringLiteral(QME_QT_BIN_DIR);
#endif
    return QLibraryInfo::path(QLibraryInfo::BinariesPath);
}

bool Builder::copyDir(const QString& from, const QString& to)
{
    QDir src(from);
    if (!src.exists())
        return true;
    if (!QDir().mkpath(to))
        return false;
    QDirIterator it(from, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString path = it.next();
        QFileInfo fi(path);
        QString target = to + "/" + src.relativeFilePath(path);
        if (fi.isDir()) {
            QDir().mkpath(target);
        } else {
            QFile::remove(target);
            if (!QFile::copy(path, target))
                return false;
            QFile::setPermissions(target, fi.permissions() | QFileDevice::WriteOwner);
        }
    }
    return true;
}

int Builder::run(const QString& program, const QStringList& args, const LogFn& log)
{
    log("$ " + program + " " + args.join(' '));
    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);
    QEventLoop loop;   // 等待時讓介面保持回應
    QObject::connect(&proc, &QProcess::readyRead, [&] {
        for (const QString& line : QString::fromLocal8Bit(proc.readAll()).split('\n', Qt::SkipEmptyParts))
            log("  " + line.trimmed());
    });
    QObject::connect(&proc, &QProcess::finished, &loop, &QEventLoop::quit);
    QObject::connect(&proc, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            loop.quit();
    });
    proc.start(program, args);
    if (!proc.waitForStarted(10000)) {
        log("  無法執行 " + program);
        return -1;
    }
    loop.exec();
    return proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : -1;
}

QString Builder::build(const Project& project, const QString& outDir, const LogFn& log)
{
    QString player = playerExecutable();
    if (player.isEmpty()) {
        log("❌ 找不到 QtMiniPlayer 執行檔。請在 Qt Creator 先建置整個專案（Build All）。");
        return QString();
    }
    QString name = project.name;
    name.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    if (name.trimmed().isEmpty())
        name = "Game";
    QDir().mkpath(outDir);
    log("🔨 開始打包「" + project.name + "」→ " + outDir);

    QString output, dataDir;
#if defined(Q_OS_MACOS)
    QDir bundleDir = QFileInfo(player).dir();   // .../QtMiniPlayer.app/Contents/MacOS
    bundleDir.cdUp();
    bundleDir.cdUp();
    QString app = QDir(outDir).filePath(name + ".app");
    QDir(app).removeRecursively();
    if (!copyDir(bundleDir.absolutePath(), app)) {
        log("❌ 複製 Player 失敗");
        return QString();
    }
    dataDir = app + "/Contents/Resources/game";
    // 修改 Info.plist 的顯示名稱
    QFile plist(app + "/Contents/Info.plist");
    if (plist.open(QIODevice::ReadOnly)) {
        QString text = QString::fromUtf8(plist.readAll());
        plist.close();
        text.replace(QRegularExpression("(<key>CFBundleName</key>\\s*<string>)[^<]*(</string>)"),
                     "\\1" + name.toHtmlEscaped() + "\\2");
        if (plist.open(QIODevice::WriteOnly | QIODevice::Truncate))
            plist.write(text.toUtf8());
    }
    output = app;
#else
    QString folder = QDir(outDir).filePath(name);
    QDir(folder).removeRecursively();
    QDir().mkpath(folder);
#if defined(Q_OS_WIN)
    QString exe = folder + "/" + name + ".exe";
#else
    QString exe = folder + "/" + name;
#endif
    if (!QFile::copy(player, exe)) {
        log("❌ 複製 Player 失敗");
        return QString();
    }
    QFile::setPermissions(exe, QFileInfo(player).permissions());
    dataDir = folder + "/game";
    output = exe;
#endif

    // 遊戲資料
    QDir().mkpath(dataDir);
    Project copy = project;
    copy.root = dataDir;
    if (!copy.save() || !copyDir(project.scenesDir(), dataDir + "/scenes") ||
        !copyDir(project.assetsDir(), dataDir + "/assets")) {
        log("❌ 複製遊戲資料失敗");
        return QString();
    }
    log("✔ 已複製場景與資源");

    // 打包 Qt 函式庫
    QString bin = qtBinDir();
#if defined(Q_OS_MACOS)
    QString deploy = bin + "/macdeployqt";
    if (QFileInfo::exists(deploy)) {
        if (run(deploy, {app, "-always-overwrite"}, log) != 0)
            log("⚠️ macdeployqt 回報錯誤（遊戲可能仍可在本機執行）");
        run("codesign", {"--force", "--deep", "--sign", "-", app}, log);   // Apple Silicon 需要簽章（ad-hoc）
    } else {
        log("⚠️ 找不到 macdeployqt（" + deploy + "），遊戲只能在已安裝 Qt 的電腦執行");
    }
#elif defined(Q_OS_WIN)
    QString deploy = bin + "/windeployqt.exe";
    if (QFileInfo::exists(deploy)) {
        if (run(deploy, {"--no-translations", "--no-system-d3d-compiler", "--no-opengl-sw", exe}, log) != 0)
            log("⚠️ windeployqt 回報錯誤");
    } else {
        log("⚠️ 找不到 windeployqt（" + deploy + "），遊戲只能在已安裝 Qt 的電腦執行");
    }
#else
    log("ℹ️ Linux：未自動打包 Qt 函式庫，目標電腦需安裝 Qt 6（或使用 linuxdeployqt）。");
#endif
    log("✅ 打包完成：" + output);
    return output;
}

void Builder::launch(const QString& output)
{
#if defined(Q_OS_MACOS)
    QProcess::startDetached("open", {output});
#else
    QProcess::startDetached(output, {}, QFileInfo(output).absolutePath());
#endif
}
