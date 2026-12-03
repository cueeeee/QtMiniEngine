// QtMiniPlayer —— 打包後的遊戲執行檔
// 遊戲資料位置：
//   macOS:   MyGame.app/Contents/Resources/game/
//   Windows: MyGame/game/（與 MyGame.exe 同層）
// 也可以用命令列指定專案資料夾：QtMiniPlayer /path/to/project
#include "GameRuntime.h"
#include "GameView.h"
#include "Log.h"
#include "Project.h"
#include <QApplication>
#include <QDir>
#include <QKeyEvent>
#include <QMessageBox>

class PlayerWindow : public GameView {
public:
    using GameView::GameView;

protected:
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_F11 && !e->isAutoRepeat()) {   // F11 切換全螢幕
            isFullScreen() ? showNormal() : showFullScreen();
            return;
        }
        GameView::keyPressEvent(e);
    }
};

static QString findGameData(const QStringList& args)
{
    if (args.size() > 1 && QDir(args[1]).exists("project.json"))
        return args[1];
    QDir appDir(QCoreApplication::applicationDirPath());
    QStringList candidates = {
        appDir.filePath("../Resources/game"),   // macOS .app
        appDir.filePath("game"),                // Windows / Linux
    };
    for (const QString& c : candidates)
        if (QDir(c).exists("project.json"))
            return QDir(c).absolutePath();
    return QString();
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QString dataDir = findGameData(app.arguments());
    if (dataDir.isEmpty()) {
        QMessageBox::critical(nullptr, "QtMiniPlayer",
                              "找不到遊戲資料（game/project.json）。\n"
                              "請用編輯器的 File ▸ Build 打包遊戲，或用命令列指定專案資料夾。");
        return 1;
    }

    Project project;
    project.load(dataDir);
    Project::setCurrent(&project);
    app.setApplicationName(project.name);

    GameRuntime runtime(&project);
    PlayerWindow window;
    window.placeholderText = "載入中…";
    window.setWindowTitle(project.name);
    window.resize(project.width, project.height);
    window.setRuntime(&runtime);
    QObject::connect(&runtime, &GameRuntime::quitRequested, &app, &QApplication::quit);
    window.show();

    if (!runtime.startScene(project.startScene)) {
        QMessageBox::critical(&window, project.name, "無法載入起始場景：" + project.startScene);
        return 1;
    }
    return app.exec();
}
