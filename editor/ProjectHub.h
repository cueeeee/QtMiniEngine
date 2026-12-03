#pragma once
// ProjectHub —— 啟動畫面（類似 Unity Hub）：最近的專案、新增專案（可選範本）、加入現有專案
#include <QDialog>

class QListWidget;
class QListWidgetItem;
class QLineEdit;
class QLabel;

class ProjectHub : public QDialog {
    Q_OBJECT
public:
    explicit ProjectHub(QWidget* parent = nullptr);
    QString selectedProject() const { return m_selected; }

    static QStringList recentProjects();
    static void addRecent(const QString& path);
    static void removeRecent(const QString& path);
    static QString templatesDir();          // 內附範本所在的資料夾

private:
    void refreshList();
    void openItem(QListWidgetItem* item);
    void addExisting();
    void newProject();
    void removeSelected();

    QListWidget* m_list;
    QString m_selected;
};

class NewProjectDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewProjectDialog(QWidget* parent = nullptr);
    QString createdPath() const { return m_created; }

private:
    void create();
    QListWidget* m_templates;
    QLineEdit* m_name;
    QLineEdit* m_location;
    QLabel* m_desc;
    QString m_created;
};
