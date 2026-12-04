#pragma once
// ProjectSettingsDialog —— 專案設定：名稱、解析度、起始場景、重力、像素風、碰撞圖層
#include <QDialog>

class Project;
class QLineEdit;
class QSpinBox;
class QDoubleSpinBox;
class QComboBox;
class QCheckBox;
class QGridLayout;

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
    QLineEdit* m_layerNames[8];
    QCheckBox* m_matrix[8][8] = {};   // 只用 j >= i 的一半（對稱）
};
