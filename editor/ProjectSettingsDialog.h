#pragma once
// ProjectSettingsDialog —— 專案設定：名稱、解析度、起始場景、重力、像素風
#include <QDialog>

class Project;
class QLineEdit;
class QSpinBox;
class QDoubleSpinBox;
class QComboBox;
class QCheckBox;

class ProjectSettingsDialog : public QDialog {
    Q_OBJECT
public:
    ProjectSettingsDialog(Project* project, QWidget* parent = nullptr);
    void apply();

private:
    Project* m_project;
    QLineEdit* m_name;
    QSpinBox* m_width;
    QSpinBox* m_height;
    QComboBox* m_scene;
    QDoubleSpinBox* m_gx;
    QDoubleSpinBox* m_gy;
    QCheckBox* m_pixel;
};
