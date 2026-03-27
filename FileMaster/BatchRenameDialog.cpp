#include "BatchRenameDialog.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

BatchRenameDialog::BatchRenameDialog(const QStringList &filePaths, QWidget *parent)
    : QDialog(parent)
    , originalFiles(filePaths)
{
    setupUI();
    updatePreview();
}

BatchRenameDialog::~BatchRenameDialog() {}

void BatchRenameDialog::setupUI()
{
    setWindowTitle("批量重命名");
    resize(1000, 700);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // 规则选择
    QHBoxLayout *ruleLayout = new QHBoxLayout;
    ruleLayout->addWidget(new QLabel("重命名规则:"));
    ruleCombo = new QComboBox;
    ruleCombo->addItems({"添加前缀/后缀", "替换文字", "编号", "时间戳", "前缀+编号"});
    ruleLayout->addWidget(ruleCombo);
    ruleLayout->addStretch();
    mainLayout->addLayout(ruleLayout);

    // 参数堆叠区域
    paramStack = new QStackedWidget;

    // 规则0: 前缀/后缀
    QWidget *page0 = new QWidget;
    QFormLayout *form0 = new QFormLayout(page0);
    prefixEdit = new QLineEdit;
    suffixEdit = new QLineEdit;
    form0->addRow("前缀:", prefixEdit);
    form0->addRow("后缀:", suffixEdit);
    paramStack->addWidget(page0);

    // 规则1: 替换文字
    QWidget *page1 = new QWidget;
    QFormLayout *form1 = new QFormLayout(page1);
    findEdit = new QLineEdit;
    replaceEdit = new QLineEdit;
    caseSensitiveCheck = new QCheckBox("区分大小写");
    form1->addRow("查找:", findEdit);
    form1->addRow("替换为:", replaceEdit);
    form1->addRow("", caseSensitiveCheck);
    paramStack->addWidget(page1);

    // 规则2: 编号（附加在原文件名后）
    QWidget *page2 = new QWidget;
    QFormLayout *form2 = new QFormLayout(page2);
    startSpin = new QSpinBox;
    startSpin->setRange(1, 999999);
    startSpin->setValue(1);
    stepSpin = new QSpinBox;
    stepSpin->setRange(1, 999);
    stepSpin->setValue(1);
    digitsSpin = new QSpinBox;
    digitsSpin->setRange(1, 6);
    digitsSpin->setValue(2);
    form2->addRow("起始编号:", startSpin);
    form2->addRow("步长:", stepSpin);
    form2->addRow("位数(填充0):", digitsSpin);
    paramStack->addWidget(page2);

    // 规则3: 时间戳
    QWidget *page3 = new QWidget;
    QFormLayout *form3 = new QFormLayout(page3);
    timeFormatCombo = new QComboBox;
    timeFormatCombo->addItems({"yyyyMMdd", "yyyy-MM-dd", "yyyyMMdd_HHmmss", "HHmmss"});
    form3->addRow("时间格式:", timeFormatCombo);
    paramStack->addWidget(page3);

    // 规则4: 前缀+编号
    QWidget *page4 = new QWidget;
    QFormLayout *form4 = new QFormLayout(page4);
    prefixNumEdit = new QLineEdit;
    prefixNumEdit->setPlaceholderText("例如: image");
    startNumSpin = new QSpinBox;
    startNumSpin->setRange(1, 999999);
    startNumSpin->setValue(1);
    stepNumSpin = new QSpinBox;
    stepNumSpin->setRange(1, 999);
    stepNumSpin->setValue(1);
    digitsNumSpin = new QSpinBox;
    digitsNumSpin->setRange(1, 6);
    digitsNumSpin->setValue(3);
    form4->addRow("前缀:", prefixNumEdit);
    form4->addRow("起始编号:", startNumSpin);
    form4->addRow("步长:", stepNumSpin);
    form4->addRow("位数(填充0):", digitsNumSpin);
    paramStack->addWidget(page4);

    mainLayout->addWidget(paramStack);

    // 预览表格
    previewTable = new QTableWidget;
    previewTable->setColumnCount(2);
    previewTable->setHorizontalHeaderLabels({"原文件名", "新文件名"});
    previewTable->horizontalHeader()->setStretchLastSection(true);
    previewTable->setAlternatingRowColors(true);
    mainLayout->addWidget(previewTable, 1);

    // 按钮
    QHBoxLayout *buttonLayout = new QHBoxLayout;
    previewButton = new QPushButton("预览");
    executeButton = new QPushButton("执行重命名");
    undoButton = new QPushButton("撤销");
    undoButton->setEnabled(false);
    buttonLayout->addWidget(previewButton);
    buttonLayout->addWidget(executeButton);
    buttonLayout->addWidget(undoButton);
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
            &BatchRenameDialog::onRuleChanged);

    // 参数变化自动预览（连接所有控件的信号）
    connect(prefixEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::onParamChanged);
    connect(suffixEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::onParamChanged);
    connect(findEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::onParamChanged);
    connect(replaceEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::onParamChanged);
    connect(caseSensitiveCheck, &QCheckBox::toggled, this, &BatchRenameDialog::onParamChanged);
    connect(startSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);
    connect(stepSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);
    connect(digitsSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);
    connect(timeFormatCombo,
            &QComboBox::currentTextChanged,
            this,
            &BatchRenameDialog::onParamChanged);
    connect(prefixNumEdit, &QLineEdit::textChanged, this, &BatchRenameDialog::onParamChanged);
    connect(startNumSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);
    connect(stepNumSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);
    connect(digitsNumSpin,
            QOverload<int>::of(&QSpinBox::valueChanged),
            this,
            &BatchRenameDialog::onParamChanged);

    connect(previewButton, &QPushButton::clicked, this, &BatchRenameDialog::onPreviewClicked);
    connect(executeButton, &QPushButton::clicked, this, &BatchRenameDialog::onExecuteClicked);
    connect(undoButton, &QPushButton::clicked, this, &BatchRenameDialog::onUndoClicked);
}

void BatchRenameDialog::onRuleChanged(int index)
{
    paramStack->setCurrentIndex(index);
    updatePreview(); // 规则变化自动预览
}

void BatchRenameDialog::onParamChanged()
{
    updatePreview(); // 参数变化自动预览
}

void BatchRenameDialog::onPreviewClicked()
{
    updatePreview(); // 手动预览
}

void BatchRenameDialog::updatePreview()
{
    operations.clear();

    // 按文件名排序，保证编号顺序固定
    QStringList sorted = originalFiles;
    std::sort(sorted.begin(), sorted.end(), [](const QString &a, const QString &b) {
        return QFileInfo(a).fileName() < QFileInfo(b).fileName();
    });

    for (int i = 0; i < sorted.size(); ++i) {
        const QString &filePath = sorted[i];
        QFileInfo info(filePath);
        QString oldName = info.fileName();
        QString newName = applyRule(oldName, info, i);

        // 跳过新旧文件名相同的操作
        if (newName.isEmpty() || newName == oldName)
            continue;

        RenameOperation op;
        op.oldPath = filePath;
        op.newPath = QDir(info.path()).filePath(newName); // 安全拼接
        op.oldName = oldName;
        op.newName = newName;
        operations.append(op);
    }

    // 填充表格
    previewTable->setRowCount(operations.size());
    for (int i = 0; i < operations.size(); ++i) {
        previewTable->setItem(i, 0, new QTableWidgetItem(operations[i].oldName));
        previewTable->setItem(i, 1, new QTableWidgetItem(operations[i].newName));
    }
}

QString BatchRenameDialog::applyRule(const QString &originalName, const QFileInfo &info, int index)
{
    int rule = ruleCombo->currentIndex();
    if (rule == 0) { // 前缀/后缀
        QString prefix = prefixEdit->text();
        QString suffix = suffixEdit->text();
        return prefix + originalName + suffix;
    } else if (rule == 1) { // 替换
        QString find = findEdit->text();
        QString replace = replaceEdit->text();
        Qt::CaseSensitivity cs = caseSensitiveCheck->isChecked() ? Qt::CaseSensitive
                                                                 : Qt::CaseInsensitive;
        QString newName = originalName;
        newName.replace(find, replace, cs);
        return newName;
    } else if (rule == 2) { // 编号（附加在原文件名后）
        int start = startSpin->value();
        int step = stepSpin->value();
        int digits = digitsSpin->value();
        int number = start + index * step;
        QString numStr = QString("%1").arg(number, digits, 10, QChar('0'));
        // 分离主名和扩展名
        QString baseName = originalName;
        QString suffix;
        int dot = originalName.lastIndexOf('.');
        if (dot != -1) {
            baseName = originalName.left(dot);
            suffix = originalName.mid(dot);
        }
        if (baseName.isEmpty())
            return "_" + numStr + suffix;
        else
            return baseName + "_" + numStr + suffix;
    } else if (rule == 3) { // 时间戳
        QString format = timeFormatCombo->currentText();
        QString timestamp = info.lastModified().toString(format);
        QString baseName = originalName;
        QString suffix;
        int dot = originalName.lastIndexOf('.');
        if (dot != -1) {
            baseName = originalName.left(dot);
            suffix = originalName.mid(dot);
        }
        if (baseName.isEmpty())
            return timestamp + "_" + suffix;
        else
            return timestamp + "_" + baseName + suffix;
    } else if (rule == 4) { // 前缀+编号（完全替换文件名主体）
        QString prefix = prefixNumEdit->text();
        if (prefix.isEmpty())
            prefix = "file"; // 默认前缀
        int start = startNumSpin->value();
        int step = stepNumSpin->value();
        int digits = digitsNumSpin->value();
        int number = start + index * step;
        QString numStr = QString("%1").arg(number, digits, 10, QChar('0'));
        // 保留扩展名
        QString suffix;
        int dot = originalName.lastIndexOf('.');
        if (dot != -1) {
            suffix = originalName.mid(dot);
        }
        return prefix + "_" + numStr + suffix;
    }
    return originalName;
}

void BatchRenameDialog::onExecuteClicked()
{
    if (operations.isEmpty()) {
        QMessageBox::warning(this, "提示", "没有可重命名的文件，请先预览。");
        return;
    }

    // 检查内部冲突
    QSet<QString> newPaths;
    for (const auto &op : operations) {
        if (newPaths.contains(op.newPath)) {
            QMessageBox::warning(this, "错误", "预览中存在重名文件，请调整规则。");
            return;
        }
        newPaths.insert(op.newPath);
    }

    // 检查目标文件是否已存在于磁盘
    for (const auto &op : operations) {
        if (QFile::exists(op.newPath)) {
            QMessageBox::warning(this,
                                 "错误",
                                 QString("目标文件已存在，请检查：%1").arg(op.newPath));
            return;
        }
    }

    // 执行重命名
    progressBar->setVisible(true);
    progressBar->setRange(0, operations.size());
    progressBar->setValue(0);

    QList<RenameOperation> executed;
    bool hasError = false;
    for (int i = 0; i < operations.size(); ++i) {
        const auto &op = operations[i];
        if (QFile::rename(op.oldPath, op.newPath)) {
            executed.append(op);
        } else {
            hasError = true;
        }
        progressBar->setValue(i + 1);
        QApplication::processEvents();
    }

    progressBar->setVisible(false);

    if (!executed.isEmpty()) {
        lastBatch = executed;
        undoButton->setEnabled(true);
    }

    if (hasError) {
        QMessageBox::warning(this, "错误", "部分文件重命名失败。");
    } else {
        QMessageBox::information(this, "完成", "批量重命名成功。");
        emit renameDone();
        // 刷新预览以显示当前文件名
        updatePreview();
    }
}

void BatchRenameDialog::onUndoClicked()
{
    if (lastBatch.isEmpty())
        return;

    progressBar->setVisible(true);
    progressBar->setRange(0, lastBatch.size());
    progressBar->setValue(0);

    QList<RenameOperation> failedToUndo;
    for (int i = 0; i < lastBatch.size(); ++i) {
        const auto &op = lastBatch[i];
        if (!QFile::rename(op.newPath, op.oldPath)) {
            failedToUndo.append(op);
        }
        progressBar->setValue(i + 1);
        QApplication::processEvents();
    }

    progressBar->setVisible(false);

    if (failedToUndo.isEmpty()) {
        QMessageBox::information(this, "撤销", "已撤销上一次重命名操作。");
        lastBatch.clear();
        undoButton->setEnabled(false);
        emit renameDone();
        updatePreview();
    } else {
        lastBatch = failedToUndo; // 保留未撤销成功的操作
        QMessageBox::warning(this,
                             "错误",
                             QString("部分文件撤销失败，剩余 %1 个无法撤销。")
                                 .arg(failedToUndo.size()));
    }
}
