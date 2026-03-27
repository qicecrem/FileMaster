#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QFileSystemModel>
#include <QListView>
#include <QMainWindow>
#include <QStandardItemModel>
#include <QStringList>
#include <QTreeView>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    // 原有槽函数
    void on_treeView_clicked(const QModelIndex &index);
    void on_tableView_doubleClicked(const QModelIndex &index);
    void on_pathLineEdit_returnPressed();
    void on_upButton_clicked();
    void on_refreshButton_clicked();
    void on_forwardButton_clicked();
    void on_backButton_clicked();
    void onDriveClicked(const QModelIndex &index);

    // 工具栏按钮槽函数
    void on_newFolderButton_clicked();
    void on_deleteButton_clicked();
    void on_renameButton_clicked();
    void on_copyButton_clicked();
    void on_cutButton_clicked();
    void on_pasteButton_clicked();
    void on_searchButton_clicked();
    void on_searchLineEdit_returnPressed();
    void on_batchRenameButton_clicked();
    void on_organizeButton_clicked();

    // 辅助函数
    void addToHistory(const QString &path);
    void updateNavButtons();
    void syncDriveSelection(const QString &path);

    void on_cleanEmptyDirsButton_clicked();

private:
    // 复制/粘贴相关辅助函数
    bool copyDir(const QString &srcPath, const QString &dstPath);
    void pasteFiles();

    int removeEmptyDirs(const QString &path);

    Ui::MainWindow *ui;
    QFileSystemModel *model;
    QStringList history;
    int currentHistoryIndex;

    // 盘符相关
    QStandardItemModel *driveModel;
    QListView *driveListView;
    QTreeView *treeView;

    // 复制/剪切剪贴板
    QStringList copySourcePaths;
    bool isCutMode;
};

#endif // MAINWINDOW_H
