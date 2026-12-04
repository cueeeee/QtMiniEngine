#include "ProjectSettingsDialog.h"
#include "Project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QTabWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

ProjectSettingsDialog::ProjectSettingsDialog(Project* project, QWidget* parent) : QDialog(parent), m_project(project)
{
    setWindowTitle("Project Settings");
    auto* lay = new QVBoxLayout(this);
    auto* tabs = new QTabWidget;
    lay->addWidget(tabs);
    auto* general = new QWidget;
    auto* glay = new QVBoxLayout(general);
    tabs->addTab(general, "General");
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
    glay->addLayout(form);

    auto* hint = new QLabel("提示：重力預設 (0, -980)；做俯視角遊戲（太空射擊、RPG）可以設成 (0, 0)。");
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#999;");
    glay->addWidget(hint);
    glay->addStretch();

    // ---- 碰撞圖層：名稱 + 互相碰撞的矩陣（對稱，只顯示一半）
    auto* layers = new QWidget;
    auto* llay = new QVBoxLayout(layers);
    tabs->addTab(layers, "Physics Layers");
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(4);
    const int n = Project::kLayers;
    for (int j = 0; j < n; ++j) {   // 欄標題（由右往左排，像 Unity）
        auto* h = new QLabel(QString::number(n - 1 - j));
        h->setAlignment(Qt::AlignCenter);
        grid->addWidget(h, 0, 2 + j);
    }
    for (int i = 0; i < n; ++i) {
        grid->addWidget(new QLabel(QString::number(i)), 1 + i, 0);
        m_layerNames[i] = new QLineEdit(project->layerNames[i]);
        m_layerNames[i]->setMaximumWidth(130);
        if (i == 0)
            m_layerNames[i]->setReadOnly(true);   // Default 固定
        grid->addWidget(m_layerNames[i], 1 + i, 1);
        for (int col = 0; col < n - i; ++col) {
            int j = n - 1 - col;
            auto* cb = new QCheckBox;
            cb->setChecked(project->layersCollide(i, j));
            cb->setToolTip(QString("圖層 %1 與 %2 會互相碰撞").arg(i).arg(j));
            m_matrix[i][j] = cb;
            grid->addWidget(cb, 1 + i, 2 + col, Qt::AlignCenter);
        }
    }
    llay->addLayout(grid);
    auto* lhint = new QLabel("勾選代表兩個圖層會產生碰撞與觸發事件。物件的圖層在 Inspector 的 Layer 欄位設定；"
                             "腳本可以用 Physics.raycast(origin, dir, dist, Physics.mask(\"Ground\")) 只偵測特定圖層。");
    lhint->setWordWrap(true);
    lhint->setStyleSheet("color:#999;");
    llay->addWidget(lhint);
    llay->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
    resize(560, sizeHint().height());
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
    for (int i = 0; i < Project::kLayers; ++i) {
        QString name = m_layerNames[i]->text().trimmed();
        if (!name.isEmpty())
            m_project->layerNames[i] = name;
        for (int j = i; j < Project::kLayers; ++j)
            if (m_matrix[i][j])
                m_project->setLayersCollide(i, j, m_matrix[i][j]->isChecked());
    }
    m_project->save();
}
