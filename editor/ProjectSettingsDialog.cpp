#include "ProjectSettingsDialog.h"
#include "Project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

ProjectSettingsDialog::ProjectSettingsDialog(Project* project, QWidget* parent) : QDialog(parent), m_project(project)
{
    setWindowTitle("Project Settings");
    auto* lay = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    m_name = new QLineEdit(project->name);
    form->addRow("遊戲名稱", m_name);

    auto* res = new QHBoxLayout;
    m_width = new QSpinBox;
    m_width->setRange(160, 7680);
    m_width->setValue(project->width);
    m_height = new QSpinBox;
    m_height->setRange(90, 4320);
    m_height->setValue(project->height);
    res->addWidget(m_width);
    res->addWidget(new QLabel("×"));
    res->addWidget(m_height);
    res->addStretch();
    form->addRow("解析度", res);

    m_scene = new QComboBox;
    m_scene->addItems(project->scenes());
    m_scene->setCurrentText(project->startScene);
    form->addRow("起始場景", m_scene);

    auto* grav = new QHBoxLayout;
    m_gx = new QDoubleSpinBox;
    m_gy = new QDoubleSpinBox;
    for (QDoubleSpinBox* s : {m_gx, m_gy}) {
        s->setRange(-100000, 100000);
        s->setSingleStep(10);
        s->setDecimals(1);
    }
    m_gx->setValue(project->gravityX);
    m_gy->setValue(project->gravityY);
    grav->addWidget(new QLabel("X"));
    grav->addWidget(m_gx);
    grav->addWidget(new QLabel("Y"));
    grav->addWidget(m_gy);
    form->addRow("重力（像素/秒²）", grav);

    m_pixel = new QCheckBox("像素風（圖片放大不模糊）");
    m_pixel->setChecked(project->pixelArt);
    form->addRow("", m_pixel);
    lay->addLayout(form);

    auto* hint = new QLabel("提示：重力預設 (0, -980)；做俯視角遊戲（太空射擊、RPG）可以設成 (0, 0)。");
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#999;");
    lay->addWidget(hint);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
    resize(480, sizeHint().height());
}

void ProjectSettingsDialog::apply()
{
    if (!m_name->text().trimmed().isEmpty())
        m_project->name = m_name->text().trimmed();
    m_project->width = m_width->value();
    m_project->height = m_height->value();
    if (!m_scene->currentText().isEmpty())
        m_project->startScene = m_scene->currentText();
    m_project->gravityX = m_gx->value();
    m_project->gravityY = m_gy->value();
    m_project->pixelArt = m_pixel->isChecked();
    m_project->save();
}
