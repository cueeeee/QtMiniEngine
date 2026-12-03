// QtMiniEditor —— 編輯器進入點
#include "MainWindow.h"
#include <QApplication>
#include <QDir>
#include <QPalette>
#include <QSettings>
#include <QStyleFactory>
#include <QTimer>

static void applyDarkTheme(QApplication& app)
{
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window, QColor(45, 45, 48));
    p.setColor(QPalette::WindowText, QColor(220, 220, 220));
    p.setColor(QPalette::Base, QColor(32, 32, 34));
    p.setColor(QPalette::AlternateBase, QColor(40, 40, 43));
    p.setColor(QPalette::ToolTipBase, QColor(60, 60, 64));
    p.setColor(QPalette::ToolTipText, QColor(230, 230, 230));
    p.setColor(QPalette::Text, QColor(220, 220, 220));
    p.setColor(QPalette::Button, QColor(58, 58, 62));
    p.setColor(QPalette::ButtonText, QColor(220, 220, 220));
    p.setColor(QPalette::Highlight, QColor(44, 93, 160));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor(130, 130, 130));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(120, 120, 120));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(120, 120, 120));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(120, 120, 120));
    app.setPalette(p);
    app.setStyleSheet(R"CSS(
        QDockWidget::title { background:#2d2d30; padding:5px; font-weight:bold; }
        QFrame#componentBox, QFrame#inspectorHeader { background:#3a3a3e; border:1px solid #2a2a2c; border-radius:5px; }
        QToolBar { spacing:4px; padding:3px; border:none; }
        QToolBar QToolButton { padding:4px 10px; border-radius:4px; }
        QToolBar QToolButton:checked { background:#2c5da0; }
        QTabBar::tab { padding:6px 14px; }
        QPlainTextEdit { font-family: Menlo, Consolas, monospace; }
    )CSS");
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("QtMiniEngine");
    QApplication::setApplicationName("QtMiniEditor");
    applyDarkTheme(app);

    MainWindow w;
    QSettings settings;
    w.restoreGeometry(settings.value("windowGeometry").toByteArray());
    bool restored = w.restoreState(settings.value("windowState").toByteArray());

    // 有指定專案（命令列）就直接開；否則顯示 Project Hub
    bool opened = false;
    if (argc > 1) {
        QString path = QString::fromLocal8Bit(argv[1]);
        if (QDir(path).exists("project.json") && w.openProject(path)) {
            w.show();
            opened = true;
        }
    }
    if (!opened && !w.showHub())
        return 0;
    if (!restored)
        QTimer::singleShot(0, &w, &MainWindow::applyDefaultLayout);
    return app.exec();
}
