#ifndef SEARCHDIALOG_H
#define SEARCHDIALOG_H

#include <QDialog>
#include <QDirIterator>
#include <QLabel>
#include <QProgressBar>
#include <QThread>
#include <QTreeWidgetItem>

class SearchWorker : public QObject
{
    Q_OBJECT
public:
    explicit SearchWorker(QObject *parent = nullptr);
public slots:
    void doSearch(const QString &path, const QString &keyword, bool recursive);
signals:
    void fileFound(const QString &filePath);
    void finished();
    void progress(int count);
};

class SearchDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SearchDialog(QWidget *parent = nullptr);
    ~SearchDialog();
    void setStartPath(const QString &path);
    void setKeyword(const QString &keyword); // 设置初始关键词
    void startSearchByKey();                 // 手动开始搜索

signals:
    void jumpToFile(const QString &path);
    void startSearch(const QString &path, const QString &keyword, bool recursive);

private slots:
    void on_searchButton_clicked();
    void onFileFound(const QString &filePath);
    void onSearchFinished();
    void onSearchProgress(int percent);
    void on_itemDoubleClicked(QTreeWidgetItem *item, int column);

private:
    QLineEdit *keywordEdit;
    QPushButton *searchButton;
    QTreeWidget *resultTree;
    QProgressBar *progressBar;
    QThread *searchThread;
    SearchWorker *worker;
    QString startPath;
    QLabel *statusLabel;
};

#endif // SEARCHDIALOG_H
