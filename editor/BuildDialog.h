#pragma once
// BuildDialog —— Build Settings：遊戲名稱、解析度、起始場景、輸出資料夾
#include <QDialog>

class Project;
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;

class BuildDialog : public QDialog {
    Q_OBJECT
public:
    BuildDialog(Project* project, bool runAfter, QWidget* parent = nullptr);
    void applyToProject();
    QString outputDir() const;
    bool runAfter() const;

private:
    Project* m_project;
    QLineEdit* m_name;
    QSpinBox* m_width;
    QSpinBox* m_height;
    QComboBox* m_scene;
    QLineEdit* m_out;
    QCheckBox* m_run;
};
