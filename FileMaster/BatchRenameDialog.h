#ifndef BATCHRENAMEDIALOG_H
#define BATCHRENAMEDIALOG_H

#include <QDialog>
#include <QFileInfo>
#include <QList>

class QComboBox;
class QStackedWidget;
class QLineEdit;
class QCheckBox;
class QSpinBox;
class QTableWidget;
class QPushButton;
class QProgressBar;

struct RenameOperation
{
    QString oldPath;
    QString newPath;
    QString oldName;
    QString newName;
};

class BatchRenameDialog : public QDialog
{
    Q_OBJECT
public:
    explicit BatchRenameDialog(const QStringList &filePaths, QWidget *parent = nullptr);
    ~BatchRenameDialog();

signals:
    void renameDone();

private slots:
    void onRuleChanged(int index);
    void onPreviewClicked();
    void onExecuteClicked();
    void onUndoClicked();
    void onParamChanged(); // 参数变化时自动预览

private:
    void setupUI();
    void updatePreview();
    QString applyRule(const QString &originalName, const QFileInfo &info, int index);

    QComboBox *ruleCombo;
    QStackedWidget *paramStack;

    // 规则0: 前缀/后缀
    QLineEdit *prefixEdit;
    QLineEdit *suffixEdit;

    // 规则1: 替换文字
    QLineEdit *findEdit;
    QLineEdit *replaceEdit;
    QCheckBox *caseSensitiveCheck;

    // 规则2: 编号（附加在原文件名后）
    QSpinBox *startSpin;
    QSpinBox *stepSpin;
    QSpinBox *digitsSpin;

    // 规则3: 时间戳
    QComboBox *timeFormatCombo;

    // 规则4: 前缀+编号（完全替换文件名主体）
    QLineEdit *prefixNumEdit;
    QSpinBox *startNumSpin;
    QSpinBox *stepNumSpin;
    QSpinBox *digitsNumSpin;

    QTableWidget *previewTable;
    QPushButton *previewButton;
    QPushButton *executeButton;
    QPushButton *undoButton;
    QProgressBar *progressBar;

    QStringList originalFiles;
    QList<RenameOperation> operations;
    QList<RenameOperation> lastBatch;
};

#endif // BATCHRENAMEDIALOG_H
