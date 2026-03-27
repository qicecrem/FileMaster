#include "OrganizeDialog.h"
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSet>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

OrganizeDialog::OrganizeDialog(const QString &targetDir, QWidget *parent)
    : QDialog(parent)
    , targetDirectory(targetDir)
    , destDirectory(targetDir)
{
    setupUI();
    scanFiles();
    onRuleChanged(0);
}

OrganizeDialog::~OrganizeDialog() {}

void OrganizeDialog::setupUI()
{
    setWindowTitle("整理文件 - " + targetDirectory);
    resize(700, 500);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // 规则选择
    QHBoxLayout *ruleLayout = new QHBoxLayout;
    ruleLayout->addWidget(new QLabel("整理规则:"));
    ruleCombo = new QComboBox;
    ruleCombo->addItems({"按时间", "按类型", "按大小", "按前缀"});
    ruleLayout->addWidget(ruleCombo);
    ruleLayout->addStretch();
    mainLayout->addLayout(ruleLayout);

    // 参数堆叠
    paramStack = new QStackedWidget;

    // 按时间
    QWidget *timePage = new QWidget;
    QFormLayout *timeForm = new QFormLayout(timePage);
    timeGranCombo = new QComboBox;
    timeGranCombo->addItems({"按年", "按月", "按日"});
    timeForm->addRow("时间粒度:", timeGranCombo);
    paramStack->addWidget(timePage);

    // 按类型（无参数）
    QWidget *typePage = new QWidget;
    paramStack->addWidget(typePage);

    // 按大小（无参数）
    QWidget *sizePage = new QWidget;
    QLabel *sizeHint = new QLabel("文件将按大小分类到：<1MB、1MB-10MB、10MB-100MB、>100MB");
    sizeHint->setWordWrap(true);
    QVBoxLayout *sizeLayout = new QVBoxLayout(sizePage);
    sizeLayout->addWidget(sizeHint);
    paramStack->addWidget(sizePage);

    // 按前缀
    QWidget *prefixPage = new QWidget;
    QFormLayout *prefixForm = new QFormLayout(prefixPage);
    prefixSepEdit = new QLineEdit("_");
    prefixForm->addRow("分隔符:", prefixSepEdit);
    paramStack->addWidget(prefixPage);

    mainLayout->addWidget(paramStack);

    // 目标目录
    QHBoxLayout *destLayout = new QHBoxLayout;
    destLayout->addWidget(new QLabel("整理到:"));
    destDirEdit = new QLineEdit(destDirectory);
    destDirEdit->setReadOnly(true);
    browseButton = new QPushButton("浏览...");
    destLayout->addWidget(destDirEdit);
    destLayout->addWidget(browseButton);
    mainLayout->addLayout(destLayout);

    // 包含子目录
    QHBoxLayout *recursiveLayout = new QHBoxLayout;
    recursiveCheck = new QCheckBox("包含子目录");
    recursiveLayout->addWidget(recursiveCheck);
    recursiveLayout->addStretch();
    mainLayout->addLayout(recursiveLayout);

    // 操作选项
    QHBoxLayout *actionLayout = new QHBoxLayout;
    moveRadio = new QRadioButton("移动");
    copyRadio = new QRadioButton("复制");
    moveRadio->setChecked(true);
    actionGroup = new QButtonGroup(this);
    actionGroup->addButton(moveRadio);
    actionGroup->addButton(copyRadio);
    actionLayout->addWidget(moveRadio);
    actionLayout->addWidget(copyRadio);
    actionLayout->addStretch();
    mainLayout->addLayout(actionLayout);

    // 重复文件处理
    QHBoxLayout *dupLayout = new QHBoxLayout;
    dupLayout->addWidget(new QLabel("重复文件:"));
    dupCombo = new QComboBox;
    dupCombo->addItems({"跳过", "覆盖", "自动重命名"});
    dupLayout->addWidget(dupCombo);
    dupLayout->addStretch();
    mainLayout->addLayout(dupLayout);

    // 预览表格
    previewTable = new QTableWidget;
    previewTable->setColumnCount(3);
    previewTable->setHorizontalHeaderLabels({"源文件", "目标路径", "状态"});
    previewTable->horizontalHeader()->setStretchLastSection(true);
    previewTable->setAlternatingRowColors(true);
    mainLayout->addWidget(previewTable, 1);

    // 按钮
    QHBoxLayout *buttonLayout = new QHBoxLayout;
    previewButton = new QPushButton("预览");
    executeButton = new QPushButton("执行整理");
    cancelButton = new QPushButton("取消");
    buttonLayout->addWidget(previewButton);
    buttonLayout->addWidget(executeButton);
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    // 进度条
    progressBar = new QProgressBar;
    progressBar->setVisible(false);
    mainLayout->addWidget(progressBar);

    // 连接信号
    connect(ruleCombo,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &OrganizeDialog::onRuleChanged);
    connect(browseButton, &QPushButton::clicked, this, &OrganizeDialog::onBrowseDest);
    connect(previewButton, &QPushButton::clicked, this, &OrganizeDialog::onPreviewClicked);
    connect(executeButton, &QPushButton::clicked, this, &OrganizeDialog::onExecuteClicked);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
}

void OrganizeDialog::onRuleChanged(int index)
{
    paramStack->setCurrentIndex(index);
}

void OrganizeDialog::onBrowseDest()
{
    QString dir = QFileDialog::getExistingDirectory(this, "选择目标目录", destDirectory);
    if (!dir.isEmpty()) {
        destDirectory = dir;
        destDirEdit->setText(dir);
    }
}

void OrganizeDialog::scanFiles()
{
    fileList.clear();
    QDir::Filters filters = QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden;
    if (recursiveCheck->isChecked()) {
        QDirIterator it(targetDirectory, filters, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            fileList.append(it.fileInfo());
            qDebug() << "Found file:" << it.fileInfo().absoluteFilePath(); // 调试输出
        }
    } else {
        QDir dir(targetDirectory);
        dir.setFilter(filters);
        fileList = dir.entryInfoList();
        for (const QFileInfo &info : fileList) {
            qDebug() << "Found file:" << info.absoluteFilePath();
        }
    }
}

void OrganizeDialog::onPreviewClicked()
{
    scanFiles();
    generateDestinations();

    previewTable->setRowCount(operations.size());
    for (int i = 0; i < operations.size(); ++i) {
        const auto &op = operations[i];
        QFileInfo srcInfo(op.sourcePath);
        previewTable->setItem(i, 0, new QTableWidgetItem(srcInfo.fileName()));
        previewTable->setItem(i, 1, new QTableWidgetItem(op.destPath));
        previewTable->setItem(i, 2, new QTableWidgetItem("待处理"));
    }
}

void OrganizeDialog::generateDestinations()
{
    operations.clear();
    for (const QFileInfo &info : fileList) {
        QString dest = generateDestPath(info);
        if (!dest.isEmpty()) {
            OrganizeOperation op;
            op.sourcePath = info.filePath();
            op.destPath = dest;
            op.success = false;
            operations.append(op);
        }
    }
}

QString OrganizeDialog::generateDestPath(const QFileInfo &info)
{
    QString fileName = info.fileName();
    int rule = ruleCombo->currentIndex();
    QString subDir;

    if (rule == 0) { // 按时间
        QDateTime mod = info.lastModified();
        if (!mod.isValid()) {
            subDir = "未知时间";
        } else {
            int gran = timeGranCombo->currentIndex();
            if (gran == 0)
                subDir = mod.toString("yyyy");
            else if (gran == 1)
                subDir = mod.toString("yyyy-MM");
            else
                subDir = mod.toString("yyyy-MM-dd");
        }
    } else if (rule == 1) { // 按类型
        QString ext = info.suffix().toLower();
        if (ext.isEmpty())
            subDir = "其他";
        else if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp"
                 || ext == "svg")
            subDir = "图片";
        else if (ext == "mp3" || ext == "wav" || ext == "flac" || ext == "aac" || ext == "ogg"
                 || ext == "m4a")
            subDir = "音频";
        else if (ext == "mp4" || ext == "avi" || ext == "mkv" || ext == "mov" || ext == "wmv"
                 || ext == "flv" || ext == "webm")
            subDir = "视频";
        else if (ext == "txt" || ext == "doc" || ext == "docx" || ext == "xls" || ext == "xlsx"
                 || ext == "ppt" || ext == "pptx" || ext == "pdf")
            subDir = "文档";
        else if (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || ext == "gz"
                 || ext == "bz2" || ext == "xz")
            subDir = "压缩包";
        else if (ext == "exe" || ext == "msi" || ext == "dmg" || ext == "pkg" || ext == "deb"
                 || ext == "rpm" || ext == "appimage")
            subDir = "安装包";
        else
            subDir = "其他";
    } else if (rule == 2) { // 按大小
        qint64 size = info.size();
        const qint64 KB = 1024;
        const qint64 MB = KB * KB;

        if (size < 1 * MB) {
            subDir = "小于1MB";
        } else if (size < 10 * MB) {
            subDir = "1MB-10MB";
        } else if (size < 100 * MB) {
            subDir = "10MB-100MB";
        } else {
            subDir = "大于100MB";
        }
    } else if (rule == 3) { // 按前缀
        QString baseName = info.completeBaseName();
        QString sep = prefixSepEdit->text().trimmed();
        if (sep.isEmpty()) {
            subDir = "无前缀";
        } else {
            int pos = baseName.indexOf(sep);
            subDir = (pos != -1) ? baseName.left(pos) : "无前缀";
        }
    }

    // 使用 QDir::filePath 安全拼接路径
    QString destDir = QDir(destDirectory).filePath(subDir);
    return QDir(destDir).filePath(fileName);
}

void OrganizeDialog::onExecuteClicked()
{
    if (operations.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先预览生成整理方案。");
        return;
    }

    if (destDirectory.isEmpty()) {
        QMessageBox::warning(this, "提示", "目标目录不能为空，请选择目标目录。");
        return;
    }

    bool copyMode = copyRadio->isChecked();
    int dupMode = dupCombo->currentIndex(); // 0:跳过, 1:覆盖, 2:自动重命名

    // 执行前禁用按钮
    previewButton->setEnabled(false);
    executeButton->setEnabled(false);
    browseButton->setEnabled(false);
    ruleCombo->setEnabled(false);
    recursiveCheck->setEnabled(false);

    progressBar->setVisible(true);
    progressBar->setRange(0, operations.size());
    progressBar->setValue(0);

    bool hasError = false;
    int successCount = 0;

    for (int i = 0; i < operations.size(); ++i) {
        OrganizeOperation &op = operations[i];
        QString srcPath = op.sourcePath;
        QString dstPath = op.destPath;

        // 更新表格状态
        if (i < previewTable->rowCount()) {
            previewTable->item(i, 2)->setText("处理中...");
        }
        QApplication::processEvents();

        // 确保目标目录存在
        QDir dir;
        QString dstDir = QFileInfo(dstPath).path();
        if (!dir.mkpath(dstDir)) {
            qWarning() << "无法创建目录:" << dstDir;
            hasError = true;
            if (i < previewTable->rowCount()) {
                previewTable->item(i, 2)->setText("失败(目录)");
            }
            progressBar->setValue(i + 1);
            continue;
        }

        bool destExists = QFile::exists(dstPath);

        // 处理目标文件已存在的情况
        if (destExists) {
            if (dupMode == 0) { // 跳过
                if (i < previewTable->rowCount()) {
                    previewTable->item(i, 2)->setText("已跳过(已存在)");
                }
                progressBar->setValue(i + 1);
                continue;
            } else if (dupMode == 1) { // 覆盖
                // 安全覆盖：先将原文件重命名为临时备份
                QString backupPath = dstPath + ".backup_"
                                     + QString::number(QDateTime::currentMSecsSinceEpoch());
                if (!QFile::rename(dstPath, backupPath)) {
                    qWarning() << "无法备份已存在的文件:" << dstPath;
                    hasError = true;
                    if (i < previewTable->rowCount()) {
                        previewTable->item(i, 2)->setText("失败(备份)");
                    }
                    progressBar->setValue(i + 1);
                    continue;
                }

                bool ok = false;
                if (copyMode) {
                    ok = QFile::copy(srcPath, dstPath);
                } else {
                    // 移动：先尝试 rename，失败则 copy+remove
                    ok = QFile::rename(srcPath, dstPath);
                    if (!ok) {
                        if (QFile::copy(srcPath, dstPath)) {
                            if (QFile::remove(srcPath)) {
                                ok = true;
                            } else {
                                QFile::remove(dstPath); // 复制成功但删除源失败，回滚
                            }
                        }
                    }
                }

                if (ok) {
                    // 操作成功，删除备份
                    QFile::remove(backupPath);
                    op.success = true;
                    successCount++;
                    if (i < previewTable->rowCount()) {
                        previewTable->item(i, 2)->setText("成功");
                    }
                } else {
                    // 操作失败，恢复备份
                    QFile::rename(backupPath, dstPath);
                    hasError = true;
                    if (i < previewTable->rowCount()) {
                        previewTable->item(i, 2)->setText("失败");
                    }
                }
            } else if (dupMode == 2) { // 自动重命名
                QFileInfo dstInfo(dstPath);
                QString base = QDir(dstInfo.path()).filePath(dstInfo.completeBaseName());
                QString suffix = dstInfo.suffix();
                QString ext = suffix.isEmpty() ? "" : "." + suffix;
                int n = 1;
                QString newPath;
                do {
                    newPath = base + QString("_%1").arg(n++) + ext;
                } while (QFile::exists(newPath));

                // 更新 destPath
                op.destPath = newPath;
                dstPath = newPath;

                bool ok = false;
                if (copyMode) {
                    ok = QFile::copy(srcPath, dstPath);
                } else {
                    ok = QFile::rename(srcPath, dstPath);
                    if (!ok) {
                        if (QFile::copy(srcPath, dstPath)) {
                            if (QFile::remove(srcPath)) {
                                ok = true;
                            } else {
                                QFile::remove(dstPath);
                            }
                        }
                    }
                }

                if (ok) {
                    op.success = true;
                    successCount++;
                    if (i < previewTable->rowCount()) {
                        previewTable->item(i, 2)->setText("成功(重命名)");
                        // 更新表格中的目标路径
                        previewTable->item(i, 1)->setText(dstPath);
                    }
                } else {
                    hasError = true;
                    if (i < previewTable->rowCount()) {
                        previewTable->item(i, 2)->setText("失败");
                    }
                }
            }
        } else {
            // 目标不存在，直接操作
            bool ok = false;
            if (copyMode) {
                ok = QFile::copy(srcPath, dstPath);
            } else {
                ok = QFile::rename(srcPath, dstPath);
                if (!ok) {
                    if (QFile::copy(srcPath, dstPath)) {
                        if (QFile::remove(srcPath)) {
                            ok = true;
                        } else {
                            QFile::remove(dstPath);
                        }
                    }
                }
            }

            if (ok) {
                op.success = true;
                successCount++;
                if (i < previewTable->rowCount()) {
                    previewTable->item(i, 2)->setText("成功");
                }
            } else {
                hasError = true;
                if (i < previewTable->rowCount()) {
                    previewTable->item(i, 2)->setText("失败");
                }
            }
        }

        progressBar->setValue(i + 1);
        QApplication::processEvents();
    }

    progressBar->setVisible(false);

    // 恢复按钮状态
    previewButton->setEnabled(true);
    executeButton->setEnabled(true);
    browseButton->setEnabled(true);
    ruleCombo->setEnabled(true);
    recursiveCheck->setEnabled(true);

    if (hasError) {
        QMessageBox::warning(this,
                             "错误",
                             QString("部分文件整理失败。成功 %1 个，失败 %2 个。")
                                 .arg(successCount)
                                 .arg(operations.size() - successCount));
    } else {
        QMessageBox::information(this,
                                 "完成",
                                 QString("文件整理成功，共处理 %1 个文件。").arg(successCount));
        emit organizeDone();
        // 可选择自动关闭对话框
        // accept();
    }
}
