#include "BuildDialog.h"
#include "Project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

BuildDialog::BuildDialog(Project* project, bool runAfter, QWidget* parent)
    : QDialog(parent), m_project(project)
{
    setWindowTitle("Build Settings");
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

    auto* outRow = new QHBoxLayout;
    QSettings settings;
    m_out = new QLineEdit(settings.value("buildDir/" + project->root, project->root + "/Builds").toString());
    auto* browse = new QPushButton("瀏覽…");
    outRow->addWidget(m_out, 1);
    outRow->addWidget(browse);
    form->addRow("輸出資料夾", outRow);
    connect(browse, &QPushButton::clicked, this, [this] {
        QString d = QFileDialog::getExistingDirectory(this, "選擇輸出資料夾", m_out->text());
        if (!d.isEmpty())
            m_out->setText(d);
    });

    m_run = new QCheckBox("打包完成後自動執行");
    m_run->setChecked(runAfter);
    form->addRow("", m_run);
    lay->addLayout(form);

#if defined(Q_OS_MACOS)
    QString note = "會產生 <b>遊戲名稱.app</b>，並用 macdeployqt 把 Qt 函式庫打包進去，可直接雙擊執行。";
#elif defined(Q_OS_WIN)
    QString note = "會產生 <b>遊戲名稱/遊戲名稱.exe</b>，並用 windeployqt 複製所需的 DLL，整個資料夾可直接拿到別台電腦執行。";
#else
    QString note = "會產生 <b>遊戲名稱/遊戲名稱</b> 執行檔（Linux 需要目標電腦已安裝 Qt 6）。";
#endif
    auto* info = new QLabel(note);
    info->setWordWrap(true);
    info->setStyleSheet("color:#aaa;");
    lay->addWidget(info);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Build");
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
    resize(520, sizeHint().height());
}

void BuildDialog::applyToProject()
{
    if (!m_name->text().trimmed().isEmpty())
        m_project->name = m_name->text().trimmed();
    m_project->width = m_width->value();
    m_project->height = m_height->value();
    if (!m_scene->currentText().isEmpty())
        m_project->startScene = m_scene->currentText();
    m_project->save();
    QSettings().setValue("buildDir/" + m_project->root, m_out->text());
}

QString BuildDialog::outputDir() const { return m_out->text(); }
bool BuildDialog::runAfter() const { return m_run->isChecked(); }
