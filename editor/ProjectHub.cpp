#include "ProjectHub.h"
#include "Project.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

// ------------------------------------------------------------------ 工具
static QPixmap placeholderIcon(const QString& text, const QColor& color, QSize size = QSize(64, 64))
{
    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(QPointF(0, 0), size).adjusted(2, 2, -2, -2), 10, 10);
    p.setPen(Qt::white);
    QFont f;
    f.setBold(true);
    f.setPixelSize(size.height() / 3);
    p.setFont(f);
    p.drawText(QRect(QPoint(0, 0), size), Qt::AlignCenter, text);
    return pm;
}

static bool copyRecursively(const QString& from, const QString& to)
{
    QDir src(from);
    if (!QDir().mkpath(to))
        return false;
    QDirIterator it(from, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString path = it.next();
        QString target = to + "/" + src.relativeFilePath(path);
        if (QFileInfo(path).isDir()) {
            QDir().mkpath(target);
        } else if (!QFile::copy(path, target)) {
            return false;
        } else {
            QFile::setPermissions(target, QFile::permissions(target) | QFileDevice::WriteOwner);
        }
    }
    return true;
}

QStringList ProjectHub::recentProjects() { return QSettings().value("recentProjects").toStringList(); }

void ProjectHub::addRecent(const QString& path)
{
    QString p = QDir(path).absolutePath();
    QStringList l = recentProjects();
    l.removeAll(p);
    l.prepend(p);
    while (l.size() > 30)
        l.removeLast();
    QSettings().setValue("recentProjects", l);
}

void ProjectHub::removeRecent(const QString& path)
{
    QStringList l = recentProjects();
    l.removeAll(path);
    QSettings().setValue("recentProjects", l);
}

QString ProjectHub::templatesDir()
{
    QStringList candidates;
#ifdef QME_TEMPLATES_DIR
    candidates << QStringLiteral(QME_TEMPLATES_DIR);
#endif
    QDir app(QCoreApplication::applicationDirPath());
    candidates << app.filePath("../Resources/templates") << app.filePath("templates");
    for (const QString& c : candidates)
        if (QDir(c).exists())
            return QDir(c).absolutePath();
    return QString();
}

// ================================================================== ProjectHub
ProjectHub::ProjectHub(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("QtMiniEngine Hub");
    resize(820, 520);
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 左側欄
    auto* side = new QWidget;
    side->setFixedWidth(210);
    side->setStyleSheet("background:#252528;");
    auto* sl = new QVBoxLayout(side);
    sl->setContentsMargins(18, 22, 18, 18);
    auto* logo = new QLabel("<span style='font-size:22px;font-weight:bold;color:#fff'>QtMiniEngine</span>"
                            "<br><span style='color:#8a8f98'>2D Game Engine · Hub</span>");
    sl->addWidget(logo);
    sl->addSpacing(24);
    auto* btnNew = new QPushButton("＋  新增專案…");
    auto* btnAdd = new QPushButton("📂  加入現有專案…");
    btnNew->setMinimumHeight(38);
    btnAdd->setMinimumHeight(34);
    btnNew->setStyleSheet("QPushButton{background:#2c5da0;color:white;font-weight:bold;border-radius:5px;}"
                          "QPushButton:hover{background:#3a6fb8;}");
    sl->addWidget(btnNew);
    sl->addWidget(btnAdd);
    sl->addStretch();
    auto* tip = new QLabel("範例遊戲可以在「新增專案」時\n選擇範本建立。");
    tip->setStyleSheet("color:#777;");
    sl->addWidget(tip);
    root->addWidget(side);

    // 右側：專案清單
    auto* main = new QWidget;
    auto* ml = new QVBoxLayout(main);
    ml->setContentsMargins(20, 20, 20, 16);
    auto* title = new QLabel("<span style='font-size:18px;font-weight:bold'>專案</span>");
    ml->addWidget(title);
    m_list = new QListWidget;
    m_list->setIconSize(QSize(44, 44));
    m_list->setSpacing(3);
    m_list->setStyleSheet("QListWidget::item{padding:8px;border-radius:5px;} "
                          "QListWidget::item:selected{background:#2c5da0;}");
    ml->addWidget(m_list, 1);
    auto* row = new QHBoxLayout;
    auto* btnRemove = new QPushButton("從清單移除");
    auto* btnReveal = new QPushButton("在檔案總管中顯示");
    auto* btnOpen = new QPushButton("開啟");
    btnOpen->setDefault(true);
    btnOpen->setMinimumWidth(110);
    row->addWidget(btnRemove);
    row->addWidget(btnReveal);
    row->addStretch();
    row->addWidget(btnOpen);
    ml->addLayout(row);
    root->addWidget(main, 1);

    connect(btnNew, &QPushButton::clicked, this, &ProjectHub::newProject);
    connect(btnAdd, &QPushButton::clicked, this, &ProjectHub::addExisting);
    connect(btnRemove, &QPushButton::clicked, this, &ProjectHub::removeSelected);
    connect(btnOpen, &QPushButton::clicked, this, [this] { openItem(m_list->currentItem()); });
    connect(btnReveal, &QPushButton::clicked, this, [this] {
        if (auto* it = m_list->currentItem())
            QDesktopServices::openUrl(QUrl::fromLocalFile(it->data(Qt::UserRole).toString()));
    });
    connect(m_list, &QListWidget::itemActivated, this, &ProjectHub::openItem);
    refreshList();
}

void ProjectHub::refreshList()
{
    m_list->clear();
    const QStringList recents = recentProjects();
    for (const QString& path : recents) {
        Project p;
        bool ok = p.load(path);
        QString name = ok ? p.name : QFileInfo(path).fileName();
        QString when = ok ? QFileInfo(p.projectFile()).lastModified().toString("yyyy-MM-dd HH:mm") : "找不到資料夾";
        auto* item = new QListWidgetItem(QString("%1\n%2   ·   %3").arg(name, QDir::toNativeSeparators(path), when));
        item->setData(Qt::UserRole, path);
        QString initials = name.left(2).toUpper();
        item->setIcon(QIcon(placeholderIcon(initials, ok ? QColor(60, 110, 180) : QColor(90, 90, 90))));
        if (!ok)
            item->setForeground(QColor(130, 130, 130));
        m_list->addItem(item);
    }
    if (recents.isEmpty()) {
        auto* item = new QListWidgetItem("還沒有任何專案 —— 按左邊的「新增專案」開始吧！");
        item->setFlags(Qt::NoItemFlags);
        m_list->addItem(item);
    } else {
        m_list->setCurrentRow(0);
    }
}

void ProjectHub::openItem(QListWidgetItem* item)
{
    if (!item || !(item->flags() & Qt::ItemIsEnabled))
        return;
    QString path = item->data(Qt::UserRole).toString();
    if (!QFileInfo::exists(path + "/project.json")) {
        if (QMessageBox::question(this, "找不到專案", "這個專案已經不存在了：\n" + path + "\n\n要從清單移除嗎？") ==
            QMessageBox::Yes) {
            removeRecent(path);
            refreshList();
        }
        return;
    }
    m_selected = path;
    addRecent(path);
    accept();
}

void ProjectHub::addExisting()
{
    QString dir = QFileDialog::getExistingDirectory(this, "選擇專案資料夾（裡面有 project.json）");
    if (dir.isEmpty())
        return;
    if (!QFileInfo::exists(dir + "/project.json")) {
        QMessageBox::warning(this, "加入專案", "這個資料夾不是 QtMiniEngine 專案（找不到 project.json）。");
        return;
    }
    addRecent(dir);
    refreshList();
}

void ProjectHub::removeSelected()
{
    QListWidgetItem* it = m_list->currentItem();
    if (!it || !(it->flags() & Qt::ItemIsEnabled))
        return;
    removeRecent(it->data(Qt::UserRole).toString());   // 只從清單移除，不刪除檔案
    refreshList();
}

void ProjectHub::newProject()
{
    NewProjectDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_selected = dlg.createdPath();
    addRecent(m_selected);
    accept();
}

// ================================================================== NewProjectDialog
NewProjectDialog::NewProjectDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("新增專案");
    resize(760, 560);
    auto* lay = new QVBoxLayout(this);
    lay->addWidget(new QLabel("<b>選擇範本</b>"));
    m_templates = new QListWidget;
    m_templates->setViewMode(QListView::IconMode);
    m_templates->setIconSize(QSize(208, 117));
    m_templates->setGridSize(QSize(232, 160));
    m_templates->setMovement(QListView::Static);
    m_templates->setResizeMode(QListView::Adjust);
    m_templates->setWordWrap(true);
    lay->addWidget(m_templates, 1);
    m_desc = new QLabel;
    m_desc->setWordWrap(true);
    m_desc->setMinimumHeight(48);
    m_desc->setStyleSheet("color:#bbb;background:#2a2a2d;padding:8px;border-radius:4px;");
    lay->addWidget(m_desc);

    // 範本：空白 + templates/ 底下的每個資料夾
    auto* empty = new QListWidgetItem(QIcon(placeholderIcon("2D", QColor(70, 70, 78), QSize(208, 117))), "空白 2D 專案");
    empty->setData(Qt::UserRole, QString());
    empty->setData(Qt::UserRole + 1, "An empty project containing a single scene with one camera.");
    m_templates->addItem(empty);
    QString tdir = ProjectHub::templatesDir();
    if (!tdir.isEmpty()) {
        for (const QFileInfo& fi : QDir(tdir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            Project p;
            if (!p.load(fi.absoluteFilePath()))
                continue;
            QPixmap preview(fi.absoluteFilePath() + "/preview.png");
            QIcon icon = preview.isNull() ? QIcon(placeholderIcon(p.name.left(2), QColor(60, 110, 180), QSize(208, 117)))
                                          : QIcon(preview.scaled(208, 117, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            auto* item = new QListWidgetItem(icon, p.name + "（範本）");
            item->setData(Qt::UserRole, fi.absoluteFilePath());
            item->setData(Qt::UserRole + 1, p.description.isEmpty() ? "範例專案" : p.description);
            m_templates->addItem(item);
        }
    }
    connect(m_templates, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* it) {
        m_desc->setText(it ? it->data(Qt::UserRole + 1).toString() : QString());
    });
    m_templates->setCurrentRow(0);

    auto* form = new QFormLayout;
    m_name = new QLineEdit("MyGame");
    form->addRow("專案名稱", m_name);
    auto* locRow = new QHBoxLayout;
    QString defLoc = QSettings().value("newProjectLocation",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/QtMiniEngine Projects").toString();
    m_location = new QLineEdit(defLoc);
    auto* browse = new QPushButton("瀏覽…");
    locRow->addWidget(m_location, 1);
    locRow->addWidget(browse);
    form->addRow("位置", locRow);
    lay->addLayout(form);
    connect(browse, &QPushButton::clicked, this, [this] {
        QString d = QFileDialog::getExistingDirectory(this, "選擇專案要放的位置", m_location->text());
        if (!d.isEmpty())
            m_location->setText(d);
    });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("建立專案");
    connect(buttons, &QDialogButtonBox::accepted, this, &NewProjectDialog::create);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
}

void NewProjectDialog::create()
{
    QString name = m_name->text().trimmed();
    QString folderName = name;
    folderName.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    if (name.isEmpty()) {
        QMessageBox::warning(this, "新增專案", "請輸入專案名稱");
        return;
    }
    QString dest = QDir(m_location->text()).filePath(folderName);
    if (QDir(dest).exists() && !QDir(dest).isEmpty()) {
        QMessageBox::warning(this, "新增專案", "這個位置已經有同名資料夾了：\n" + dest);
        return;
    }
    QString tpl = m_templates->currentItem() ? m_templates->currentItem()->data(Qt::UserRole).toString() : QString();
    bool ok;
    if (tpl.isEmpty()) {
        ok = Project::create(dest, name);
    } else {
        ok = copyRecursively(tpl, dest);
        QFile::remove(dest + "/preview.png");
        Project p;
        if (ok && p.load(dest)) {
            p.name = name;
            p.description.clear();
            ok = p.save();
        }
    }
    if (!ok) {
        QMessageBox::warning(this, "新增專案", "建立專案失敗：\n" + dest);
        return;
    }
    QSettings().setValue("newProjectLocation", m_location->text());
    m_created = dest;
    accept();
}
