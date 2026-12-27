#include "masa.h"
#include <KApplicationTrader>
#include <KService>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

// Only entries in the installed applications catalog can be made executable
// from the picker. Ordinary files dropped on the desktop keep their modes.
void Desktop::addApplication(QPoint point) {
    QDialog dialog;
    dialog.setWindowTitle(ui("Add application", "Program ekle"));
    dialog.setWindowIcon(QIcon::fromTheme("applications-all"));
    dialog.setScreen(screen());
    dialog.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    dialog.resize(qMin(434, width() - 40), qMin(480, height() - 100));
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(12);
    auto heading = new QLabel(ui("Add a shortcut to the desktop", "Masaüstüne kısayol ekle"));
    heading->setFont(uiFont(17, QFont::DemiBold));
    layout->addWidget(heading);
    auto search = new QLineEdit;
    search->setClearButtonEnabled(true);
    search->setPlaceholderText(ui("Search installed applications…", "Yüklü programlarda ara…"));
    layout->addWidget(search);
    auto list = new QListWidget;
    list->setIconSize(QSize(28, 28));
    list->setUniformItemSizes(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(list, 1);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto addButton = buttons->button(QDialogButtonBox::Ok);
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel", "İptal"));
    addButton->setText(ui("Add shortcut", "Kısayol ekle"));
    addButton->setDefault(true);
    layout->addWidget(buttons);
    dialog.setStyleSheet(
        "QDialog{background:#181f30;color:#eff3ff;}QLabel{color:#edf3ff;}QLineEdit,QListWidget{background:#101726;color:#edf3ff;border:"
        "1px solid "
        "#394862;border-radius:9px;padding:8px;}QListWidget::item{padding:5px;border-radius:6px;}QListWidget::item:selected{background:"
        "#345585;color:white;}QPushButton{background:#2a3852;color:#eef4ff;border:0;border-radius:7px;padding:8px "
        "16px;}QPushButton:default{background:#9bc7ff;color:#0b1c39;}QPushButton:hover{background:#4b6b99;color:white;}QPushButton:"
        "disabled{background:#262e42;color:#8290a9;}");
    auto apps = KApplicationTrader::query(
        [](const KService::Ptr &app) { return app && app->isApplication() && !app->noDisplay() && !app->name().isEmpty(); });
    std::sort(apps.begin(), apps.end(),
              [](const auto &a, const auto &b) { return QString::localeAwareCompare(a->name(), b->name()) < 0; });
    QSet<QString> paths;
    for (const auto &app : apps) {
        auto path = app->entryPath();
        if (!QDir::isAbsolutePath(path))
            path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, path);
        if (!path.endsWith(".desktop") || !QFileInfo(path).isFile() || paths.contains(path))
            continue;
        paths.insert(path);
        auto icon = app->icon().startsWith('/') ? QIcon(app->icon())
                                                : QIcon::fromTheme(app->icon(), QIcon::fromTheme("application-x-executable"));
        auto row = new QListWidgetItem(icon, app->name(), list);
        row->setToolTip(path);
        row->setData(Qt::UserRole, path);
        row->setData(Qt::UserRole + 1, app->name() + " " + app->genericName() + " " + app->desktopEntryName());
    }
    auto filter = [list, addButton](const QString &query) {
        int first = -1;
        for (int i = 0; i < list->count(); ++i) {
            auto item = list->item(i);
            bool match = item->data(Qt::UserRole + 1).toString().contains(query.trimmed(), Qt::CaseInsensitive);
            item->setHidden(!match);
            if (match && first < 0)
                first = i;
        }
        list->setCurrentRow(first);
        addButton->setEnabled(first >= 0);
    };
    connect(search, &QLineEdit::textChanged, &dialog, filter);
    connect(list, &QListWidget::itemDoubleClicked, &dialog, [&dialog](QListWidgetItem *) { dialog.accept(); });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    filter({});
    search->setFocus();
    focusDialog(&dialog);
    if (dialog.exec() != QDialog::Accepted || !list->currentItem() || list->currentItem()->isHidden())
        return;
    const auto source = list->currentItem()->data(Qt::UserRole).toString();
    if (!paths.contains(source))
        return;
    const auto dest = QDir(s->folder).filePath(QFileInfo(source).fileName());
    if (QFileInfo::exists(dest) || QFileInfo(dest).isSymLink()) {
        s->setSelection({dest});
        message(ui("A file with this name already exists", "Bu adla bir dosya zaten var"), QFileInfo(dest).fileName());
        return;
    }
    QFile input(source), outputFile(dest);
    if (!input.open(QIODevice::ReadOnly) || input.size() < 1 || input.size() > 1024 * 1024) {
        message(ui("Could not read the launcher", "Program kısayolu okunamadı"), QFileInfo(source).fileName());
        return;
    }
    const auto data = input.readAll();
    if (data.size() != input.size() || !outputFile.open(QIODevice::NewOnly | QIODevice::WriteOnly)) {
        message(ui("Could not add shortcut", "Kısayol eklenemedi"), QFileInfo(dest).fileName());
        return;
    }
    if (outputFile.write(data) != data.size() || !outputFile.flush() ||
        !outputFile.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        outputFile.remove();
        message(ui("Could not save shortcut", "Kısayol kaydedilemedi"), QFileInfo(dest).fileName());
        return;
    }
    outputFile.close();
    s->place({dest}, output, (point.x() - LEFT) / CELL_W, page * rows() + qBound(0, (point.y() - TOP) / CELL_H, rows() - 1));
    s->setSelection({dest});
    cursorFile = dest;
}
