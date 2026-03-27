#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <BatchRenameDialog.h>
#include <OrganizeDialog.h>
#include <SearchDialog.h>
#include <QAbstractItemView>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QProgressDialog>
#include <QStandardItemModel>
#include <QTimer>
#include <QUrl>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 创建文件系统模型
    model = new QFileSystemModel(this);
    model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    QString rootPath = QDir::rootPath();
    model->setRootPath(rootPath);

    // 获取 UI 中的控件指针
    driveListView = ui->driveListView;
    treeView = ui->treeView;

    // 创建盘符模型并填充数据
    driveModel = new QStandardItemModel(this);
    QFileInfoList driveInfoList = QDir::drives();
    QStringList drives;
    for (const QFileInfo &driveInfo : driveInfoList) {
        drives << driveInfo.absoluteFilePath();
    }
    for (const QString &drive : drives) {
        QStandardItem *item = new QStandardItem(drive);
        item->setData(drive, Qt::UserRole);
        driveModel->appendRow(item);
    }
    driveListView->setModel(driveModel);
    driveListView->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // 设置目录树
    treeView->setModel(model);
    treeView->hideColumn(1);
    treeView->hideColumn(2);
    treeView->hideColumn(3);

    // 设置文件列表模型
    ui->tableView->setModel(model);
    ui->tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableView->setAlternatingRowColors(true);
    ui->tableView->verticalHeader()->setVisible(false);
    ui->tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->tableView->setShowGrid(false);
    // 连接信号
    connect(driveListView, &QListView::clicked, this, &MainWindow::onDriveClicked);
    connect(treeView, &QTreeView::clicked, this, &MainWindow::on_treeView_clicked);

    // 设置 splitter 比例
    ui->splitter->setSizes({150, 650});

    // 初始化地址栏和历史
    ui->pathLineEdit->setText(rootPath);
    history.clear();
    currentHistoryIndex = -1;
    addToHistory(rootPath);

    // 默认选中第一个盘符
    if (driveModel->rowCount() > 0) {
        onDriveClicked(driveModel->index(0, 0));
        driveListView->setCurrentIndex(driveModel->index(0, 0));
    }

    // 初始化剪贴板相关变量
    copySourcePaths.clear();
    isCutMode = false;
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ==================== 历史记录相关 ====================
void MainWindow::addToHistory(const QString &path)
{
    // 如果当前索引不是最后，删除后面的历史
    if (currentHistoryIndex >= 0 && currentHistoryIndex < history.size() - 1) {
        history.erase(history.begin() + currentHistoryIndex + 1, history.end());
    }
    history.append(path);
    currentHistoryIndex = history.size() - 1;
    updateNavButtons();
}

void MainWindow::updateNavButtons()
{
    ui->backButton->setEnabled(currentHistoryIndex > 0);
    ui->forwardButton->setEnabled(currentHistoryIndex < history.size() - 1);
}

// ==================== 盘符列表点击 ====================
void MainWindow::onDriveClicked(const QModelIndex &index)
{
    QString drivePath = index.data(Qt::UserRole).toString();
    QModelIndex driveIndex = model->index(drivePath);
    if (driveIndex.isValid()) {
        treeView->setRootIndex(driveIndex);
        ui->tableView->setRootIndex(driveIndex);
        ui->pathLineEdit->setText(drivePath);
        addToHistory(drivePath);
    }
}

// ==================== 同步盘符高亮（跨平台修正）====================
void MainWindow::syncDriveSelection(const QString &path)
{
#ifdef Q_OS_WIN
    // Windows 盘符逻辑
    QString drive = path.left(3);
    if (drive.length() >= 2 && drive[1] == ':') {
        if (!drive.endsWith('/'))
            drive += '/';
        QModelIndexList matches = driveModel->match(driveModel->index(0, 0),
                                                    Qt::UserRole,
                                                    drive,
                                                    1,
                                                    Qt::MatchExactly);
        if (!matches.isEmpty())
            driveListView->setCurrentIndex(matches.first());
    }
#else
    // Unix 系统：根目录为 "/"
    QModelIndexList matches = driveModel->match(driveModel->index(0, 0),
                                                Qt::UserRole,
                                                "/",
                                                1,
                                                Qt::MatchExactly);
    if (!matches.isEmpty())
        driveListView->setCurrentIndex(matches.first());
#endif
}

// ==================== 目录树点击 ====================
void MainWindow::on_treeView_clicked(const QModelIndex &index)
{
    QString path = model->filePath(index);
    ui->tableView->setRootIndex(index);
    ui->pathLineEdit->setText(path);
    addToHistory(path);
    syncDriveSelection(path);
}

// ==================== 文件列表双击 ====================
void MainWindow::on_tableView_doubleClicked(const QModelIndex &index)
{
    if (model->isDir(index)) {
        QString newPath = model->filePath(index);
        ui->tableView->setRootIndex(index);
        treeView->setCurrentIndex(index);
        treeView->expand(index);
        ui->pathLineEdit->setText(newPath);
        addToHistory(newPath);
        syncDriveSelection(newPath);
    } else {
        QString filePath = model->filePath(index);
        QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    }
}

// ==================== 地址栏回车 ====================
void MainWindow::on_pathLineEdit_returnPressed()
{
    QString path = ui->pathLineEdit->text();
    QModelIndex index = model->index(path);
    if (index.isValid() && model->isDir(index)) {
        ui->tableView->setRootIndex(index);
        QFileInfo info = model->fileInfo(index);
        if (info.isRoot()) {
            treeView->setRootIndex(index);
        } else {
            QString absolutePath = info.absoluteFilePath();
            QString rootPath;
#ifdef Q_OS_WIN
            if (absolutePath.length() >= 2 && absolutePath[1] == ':') {
                rootPath = absolutePath.left(2) + '/';
            } else {
                rootPath = QDir::rootPath();
            }
#else
            rootPath = "/";
#endif
            QModelIndex rootIndex = model->index(rootPath);
            if (rootIndex.isValid()) {
                treeView->setRootIndex(rootIndex);
            }
        }
        QTimer::singleShot(50, this, [=]() {
            treeView->setCurrentIndex(index);
            treeView->expand(index);
            treeView->scrollTo(index);
        });

        addToHistory(path);
        syncDriveSelection(path);
    } else if (index.isValid()) {
        QString filePath = model->filePath(index);
        QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    } else {
        ui->pathLineEdit->setText(model->filePath(ui->tableView->rootIndex()));
        QMessageBox::warning(this, "错误", "路径不存在或不是目录！");
    }
}

// ==================== 上级目录 ====================
void MainWindow::on_upButton_clicked()
{
    QModelIndex current = ui->tableView->rootIndex();
    QModelIndex parent = current.parent();
    if (parent.isValid()) {
        ui->tableView->setRootIndex(parent);
        treeView->setCurrentIndex(parent);
        treeView->expand(parent);
        ui->pathLineEdit->setText(model->filePath(parent));
        addToHistory(model->filePath(parent));
        syncDriveSelection(model->filePath(parent));
    }
}

// ==================== 刷新（修正版）====================
void MainWindow::on_refreshButton_clicked()
{
    // 保存当前目录路径
    QString currentPath = model->filePath(ui->tableView->rootIndex());
    // 强制重新扫描整个文件系统（模型会发出 layoutChanged 等信号）
    model->setRootPath(model->rootPath());
    // 等待模型更新（可选）
    QApplication::processEvents();
    // 尝试恢复当前目录的索引
    QModelIndex newIndex = model->index(currentPath);
    if (newIndex.isValid()) {
        ui->tableView->setRootIndex(newIndex);
        treeView->setCurrentIndex(newIndex);
    }
}

// ==================== 后退 ====================
void MainWindow::on_backButton_clicked()
{
    if (currentHistoryIndex > 0) {
        currentHistoryIndex--;
        QString path = history.at(currentHistoryIndex);
        QModelIndex index = model->index(path);
        if (index.isValid()) {
            ui->tableView->setRootIndex(index);
            QString rootDrive;
#ifdef Q_OS_WIN
            rootDrive = path.left(3);
            if (!rootDrive.endsWith('/'))
                rootDrive += '/';
#else
            rootDrive = "/";
#endif
            QModelIndex rootIdx = model->index(rootDrive);
            if (treeView->rootIndex() != rootIdx) {
                treeView->setRootIndex(rootIdx);
            }
            treeView->setCurrentIndex(index);
            treeView->expand(index);
            ui->pathLineEdit->setText(path);
            syncDriveSelection(path);
            updateNavButtons();
        }
    }
}

// ==================== 前进 ====================
void MainWindow::on_forwardButton_clicked()
{
    if (currentHistoryIndex < history.size() - 1) {
        currentHistoryIndex++;
        QString path = history.at(currentHistoryIndex);
        QModelIndex index = model->index(path);
        if (index.isValid()) {
            ui->tableView->setRootIndex(index);
            QString rootDrive;
#ifdef Q_OS_WIN
            rootDrive = path.left(3);
            if (!rootDrive.endsWith('/'))
                rootDrive += '/';
#else
            rootDrive = "/";
#endif
            QModelIndex rootIdx = model->index(rootDrive);
            if (treeView->rootIndex() != rootIdx) {
                treeView->setRootIndex(rootIdx);
            }
            treeView->setCurrentIndex(index);
            treeView->expand(index);
            ui->pathLineEdit->setText(path);
            syncDriveSelection(path);
            updateNavButtons();
        }
    }
}

// ==================== 新建文件夹 ====================
void MainWindow::on_newFolderButton_clicked()
{
    QModelIndex current = ui->tableView->rootIndex();
    QString currentPath = model->filePath(current);
    QString newFolderPath = currentPath + "/新建文件夹";

    int i = 1;
    while (QDir(newFolderPath).exists()) {
        newFolderPath = currentPath + QString("/新建文件夹(%1)").arg(i++);
    }

    if (QDir().mkdir(newFolderPath)) {
        QModelIndex newIndex = model->index(newFolderPath);
        ui->tableView->scrollTo(newIndex);
        ui->tableView->setCurrentIndex(newIndex);
    } else {
        QMessageBox::warning(this, "错误", "创建文件夹失败！");
    }
}

// ==================== 删除（增加只读处理）====================
void MainWindow::on_deleteButton_clicked()
{
    QItemSelectionModel *selection = ui->tableView->selectionModel();
    QModelIndexList indexes = selection->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要删除的文件或文件夹。");
        return;
    }

    int ret = QMessageBox::question(this,
                                    "确认删除",
                                    QString("确定要删除选中的 %1 个项目吗？").arg(indexes.size()),
                                    QMessageBox::Yes | QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    bool success = true;
    QStringList failedItems;

    for (const QModelIndex &index : indexes) {
        QString filePath = model->filePath(index);
        QFileInfo info(filePath);

        // 尝试设置写权限（对于只读文件）
        QFile::Permissions perms = QFile::permissions(filePath);
        if (!(perms & QFile::WriteOwner)) {
            QFile::setPermissions(filePath, perms | QFile::WriteOwner);
        }

        if (info.isDir()) {
            QDir dir(filePath);
            if (!dir.removeRecursively()) {
                success = false;
                failedItems << filePath;
            }
        } else {
            QFile file(filePath);
            if (!file.remove()) {
                success = false;
                failedItems << filePath;
            }
        }
    }

    if (!success) {
        QMessageBox::warning(this, "错误", "部分项目删除失败:\n" + failedItems.join("\n"));
    }
}

// ==================== 重命名（增加冲突处理）====================
void MainWindow::on_renameButton_clicked()
{
    QItemSelectionModel *selection = ui->tableView->selectionModel();
    QModelIndexList indexes = selection->selectedRows();
    if (indexes.size() != 1) {
        QMessageBox::information(this, "提示", "请选择一个文件或文件夹进行重命名。");
        return;
    }

    QModelIndex index = indexes.first();
    QString oldPath = model->filePath(index);
    QFileInfo info(oldPath);
    QString oldName = info.fileName();

    bool ok;
    QString newName
        = QInputDialog::getText(this, "重命名", "新名称:", QLineEdit::Normal, oldName, &ok);
    if (!ok || newName.isEmpty() || newName == oldName)
        return;

    if (newName.contains('/') || newName.contains('\\') || newName.contains(':')) {
        QMessageBox::warning(this, "错误", "文件名包含非法字符！");
        return;
    }

    QString newPath = info.path() + "/" + newName;

    // 检查目标是否已存在
    if (QFile::exists(newPath)) {
        int ret = QMessageBox::question(
            this,
            "文件已存在",
            QString("目标文件 %1 已存在。是否覆盖？\n选择「否」将自动添加数字后缀。").arg(newName),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
        if (ret == QMessageBox::Cancel) {
            return;
        } else if (ret == QMessageBox::No) {
            // 自动重命名：添加 (1)、(2) 等
            QString base = newPath;
            QString suffix;
            int dot = newPath.lastIndexOf('.');
            if (dot != -1) {
                base = newPath.left(dot);
                suffix = newPath.mid(dot);
            }
            int counter = 1;
            do {
                newPath = base + QString(" (%1)").arg(counter++) + suffix;
            } while (QFile::exists(newPath));
        } else {
            // 覆盖：先删除原目标
            if (!QFile::remove(newPath)) {
                QMessageBox::warning(this, "错误", "无法删除已存在的文件，请检查权限。");
                return;
            }
        }
    }

    if (QFile::rename(oldPath, newPath)) {
        // 成功
    } else {
        QMessageBox::warning(this, "错误", "重命名失败！");
    }
}

// ==================== 复制 ====================
void MainWindow::on_copyButton_clicked()
{
    QItemSelectionModel *selection = ui->tableView->selectionModel();
    QModelIndexList indexes = selection->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要复制的文件或文件夹。");
        return;
    }

    copySourcePaths.clear();
    for (const QModelIndex &index : indexes) {
        copySourcePaths << model->filePath(index);
    }
    isCutMode = false;
    ui->statusbar->showMessage(QString("已选择 %1 个项目，请点击粘贴").arg(copySourcePaths.size()));
}

// ==================== 剪切 ====================
void MainWindow::on_cutButton_clicked()
{
    QItemSelectionModel *selection = ui->tableView->selectionModel();
    QModelIndexList indexes = selection->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要剪切的文件或文件夹。");
        return;
    }

    copySourcePaths.clear();
    for (const QModelIndex &index : indexes) {
        copySourcePaths << model->filePath(index);
    }
    isCutMode = true;
    ui->statusbar->showMessage(QString("已选择 %1 个项目，请点击粘贴").arg(copySourcePaths.size()));
}

// ==================== 粘贴辅助函数：递归复制目录 ====================
bool MainWindow::copyDir(const QString &srcPath, const QString &dstPath)
{
    QDir srcDir(srcPath);
    if (!srcDir.exists())
        return false;

    QDir dstDir(dstPath);
    if (!dstDir.mkpath(dstPath))
        return false;

    QFileInfoList entries = srcDir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : entries) {
        QString srcItem = info.absoluteFilePath();
        QString dstItem = dstPath + "/" + info.fileName();

        if (info.isDir()) {
            if (!copyDir(srcItem, dstItem))
                return false;
        } else {
            if (!QFile::copy(srcItem, dstItem))
                return false;
        }
    }
    return true;
}

// ==================== 粘贴核心逻辑（修正覆盖检查）====================
void MainWindow::pasteFiles()
{
    if (copySourcePaths.isEmpty()) {
        QMessageBox::information(this, "提示", "没有可粘贴的内容。");
        return;
    }

    QModelIndex destIndex = ui->tableView->rootIndex();
    QString destDir = model->filePath(destIndex);

    bool hasError = false;
    QStringList failedItems;
    int total = copySourcePaths.size();
    int processed = 0;

    QProgressDialog progress("正在粘贴...", "取消", 0, total, this);
    progress.setWindowModality(Qt::WindowModal);

    for (const QString &sourcePath : copySourcePaths) {
        if (progress.wasCanceled()) {
            if (isCutMode) {
                QMessageBox::warning(this,
                                     "警告",
                                     "粘贴已取消，但部分文件可能已被移动，无法自动回滚。");
            }
            break;
        }

        QFileInfo sourceInfo(sourcePath);
        QString destPath = destDir + "/" + sourceInfo.fileName();

        // 处理目标已存在
        if (QFile::exists(destPath)) {
            int ret = QMessageBox::question(this,
                                            "文件已存在",
                                            QString("目标文件 %1 已存在，是否覆盖？")
                                                .arg(sourceInfo.fileName()),
                                            QMessageBox::Yes | QMessageBox::No
                                                | QMessageBox::Cancel);
            if (ret == QMessageBox::Cancel) {
                break;
            } else if (ret == QMessageBox::No) {
                processed++;
                progress.setValue(processed);
                continue; // 跳过
            } else {
                // 覆盖前先删除原目标，并检查是否成功
                bool removed = false;
                if (sourceInfo.isDir()) {
                    removed = QDir(destPath).removeRecursively();
                } else {
                    removed = QFile::remove(destPath);
                }
                if (!removed) {
                    hasError = true;
                    failedItems << sourcePath + " (无法删除已存在的目标)";
                    processed++;
                    progress.setValue(processed);
                    continue;
                }
            }
        }

        // 执行复制或移动
        bool ok = false;
        if (isCutMode) {
            if (sourceInfo.isDir()) {
                ok = copyDir(sourcePath, destPath);
                if (ok)
                    QDir(sourcePath).removeRecursively();
            } else {
                ok = QFile::copy(sourcePath, destPath);
                if (ok)
                    QFile::remove(sourcePath);
            }
        } else {
            if (sourceInfo.isDir()) {
                ok = copyDir(sourcePath, destPath);
            } else {
                ok = QFile::copy(sourcePath, destPath);
            }
        }

        if (!ok) {
            hasError = true;
            failedItems << sourcePath;
        }

        processed++;
        progress.setValue(processed);
    }

    if (hasError) {
        QMessageBox::warning(this, "错误", "部分项目粘贴失败:\n" + failedItems.join("\n"));
    } else {
        ui->statusbar->showMessage("粘贴完成", 3000);
    }

    if (isCutMode) {
        copySourcePaths.clear();
        isCutMode = false;
    }
}

// ==================== 粘贴按钮 ====================
void MainWindow::on_pasteButton_clicked()
{
    pasteFiles();
}

// ==================== 搜索按钮 ====================
void MainWindow::on_searchButton_clicked()
{
    SearchDialog *dlg = new SearchDialog(this);
    dlg->setStartPath(model->filePath(ui->tableView->rootIndex()));
    QString keyword = ui->searchLineEdit->text().trimmed();
    if (!keyword.isEmpty()) {
        dlg->setKeyword(keyword);
        dlg->startSearchByKey();
    }
    connect(dlg, &SearchDialog::jumpToFile, this, [=](const QString &path) {
        QModelIndex index = model->index(path);
        if (index.isValid()) {
            QModelIndex dirIndex = index;
            if (!model->isDir(index)) {
                dirIndex = index.parent();
            }
            ui->tableView->setRootIndex(dirIndex);
            treeView->setCurrentIndex(dirIndex);
            treeView->expand(dirIndex);
            ui->pathLineEdit->setText(model->filePath(dirIndex));

            if (!model->isDir(index)) {
                QTimer::singleShot(100, [=]() {
                    ui->tableView->setCurrentIndex(index);
                    ui->tableView->scrollTo(index);
                });
            }
        }
    });
    dlg->show();
}

// ==================== 搜索框回车 ====================
void MainWindow::on_searchLineEdit_returnPressed()
{
    on_searchButton_clicked();
}

// ==================== 批量重命名 ====================
void MainWindow::on_batchRenameButton_clicked()
{
    QItemSelectionModel *selection = ui->tableView->selectionModel();
    QModelIndexList indexes = selection->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要重命名的文件或文件夹。");
        return;
    }

    QStringList filePaths;
    for (const QModelIndex &index : indexes) {
        filePaths << model->filePath(index);
    }

    BatchRenameDialog *dlg = new BatchRenameDialog(filePaths, this);
    // 移除 model->refresh 调用，依赖自动更新
    connect(dlg, &BatchRenameDialog::renameDone, this, []() {
        // 无需手动刷新，QFileSystemModel 会自动监视文件系统变化
    });
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

// ==================== 整理文件 ====================
void MainWindow::on_organizeButton_clicked()
{
    QString currentDir = model->filePath(ui->tableView->rootIndex());
    OrganizeDialog *dlg = new OrganizeDialog(currentDir, this);
    // 移除 model->refresh 调用
    connect(dlg, &OrganizeDialog::organizeDone, this, []() {
        // 无需手动刷新
    });
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

void MainWindow::on_cleanEmptyDirsButton_clicked()
{
    // 获取当前目录路径
    QString currentPath = model->filePath(ui->tableView->rootIndex());
    if (currentPath.isEmpty()) {
        QMessageBox::warning(this, "提示", "无法获取当前目录路径。");
        return;
    }

    int ret = QMessageBox::question(
        this,
        "确认清除",
        QString("确定要删除目录 \"%1\" 下的所有空子目录吗？此操作不可撤销。").arg(currentPath),
        QMessageBox::Yes | QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    // 禁用按钮并显示等待光标
    QPushButton *btn = qobject_cast<QPushButton *>(sender());
    if (btn)
        btn->setEnabled(false);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QDir dir(currentPath);

    int removedCount = 0;
    QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    foreach (const QFileInfo &entry, entries) {
        removedCount += removeEmptyDirs(entry.absoluteFilePath());
    }

    QApplication::restoreOverrideCursor();
    if (btn)
        btn->setEnabled(true);

    QMessageBox::information(this, "完成", QString("已删除 %1 个空目录。").arg(removedCount));

    // 可选：刷新当前视图（因为目录结构已变）
    on_refreshButton_clicked(); // 调用已有的刷新功能
}

int MainWindow::removeEmptyDirs(const QString &path)
{
    int count = 0;
    QDir dir(path);
    if (!dir.exists())
        return 0;

    // 递归处理子目录
    QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    foreach (const QFileInfo &entry, entries) {
        count += removeEmptyDirs(entry.absoluteFilePath());
    }

    // 如果当前目录为空，则删除它
    if (dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty()) {
        if (dir.rmdir(path)) {
            count++;
        }
    }
    return count;
}
