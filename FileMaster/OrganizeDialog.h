#ifndef ORGANIZEDIALOG_H
#define ORGANIZEDIALOG_H

#include <QDialog>
#include <QFileInfo>
#include <QList>

class QComboBox;
class QStackedWidget;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QButtonGroup;
class QTableWidget;
class QProgressBar;
class QCheckBox;

struct OrganizeOperation
{
    QString sourcePath;
    QString destPath;
    bool success;
};

class OrganizeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit OrganizeDialog(const QString &targetDir, QWidget *parent = nullptr);
    ~OrganizeDialog();

signals:
    void organizeDone();

private slots:
    void onRuleChanged(int index);
    void onBrowseDest();
    void onPreviewClicked();
    void onExecuteClicked();

private:
    void setupUI();
    void scanFiles();
    void generateDestinations();
    QString generateDestPath(const QFileInfo &info);

    // UI控件
    QComboBox *ruleCombo;
    QStackedWidget *paramStack;

    // 参数控件
    QComboBox *timeGranCombo; // 按时间粒度
    QLineEdit *prefixSepEdit; // 按前缀分隔符

    QLineEdit *destDirEdit;
    QPushButton *browseButton;
    QRadioButton *moveRadio;
    QRadioButton *copyRadio;
    QButtonGroup *actionGroup;
    QComboBox *dupCombo;       // 重复文件处理方式：0-跳过，1-覆盖，2-自动重命名
    QCheckBox *recursiveCheck; // 是否包含子目录

    QTableWidget *previewTable;
    QPushButton *previewButton;
    QPushButton *executeButton;
    QPushButton *cancelButton;
    QProgressBar *progressBar;

    // 数据
    QString targetDirectory;
    QString destDirectory;
    QFileInfoList fileList;
    QList<OrganizeOperation> operations;
};

#endif // ORGANIZEDIALOG_H
