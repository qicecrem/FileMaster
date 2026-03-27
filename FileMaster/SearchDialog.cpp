#include "SearchDialog.h"
#include <QDateTime>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTreeWidget>
#include <QVBoxLayout>

// SearchWorker implementation
SearchWorker::SearchWorker(QObject *parent)
    : QObject(parent)
{}

void SearchWorker::doSearch(const QString &path, const QString &keyword, bool recursive)
{
    QDirIterator::IteratorFlag flag = recursive ? QDirIterator::Subdirectories
                                                : QDirIterator::NoIteratorFlags;
    QDirIterator it(path, QStringList() << "*" + keyword + "*", QDir::Files, flag);
    int count = 0;
    while (it.hasNext()) {
        it.next();
        emit fileFound(it.filePath());
        count++;
        if (count % 10 == 0) {
            emit progress(count);
        }
    }
    emit progress(count);
    emit finished();
}

// SearchDialog implementation
SearchDialog::SearchDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("搜索文件");
    resize(1000, 700);

    // 创建UI控件
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *searchLayout = new QHBoxLayout;
    QLabel *keywordLabel = new QLabel("关键词:", this);
    keywordEdit = new QLineEdit(this);
    searchButton = new QPushButton("搜索", this);
    searchLayout->addWidget(keywordLabel);
    searchLayout->addWidget(keywordEdit);
    searchLayout->addWidget(searchButton);

    resultTree = new QTreeWidget(this);
    resultTree->setHeaderLabels(QStringList() << "名称"
                                              << "路径"
                                              << "大小"
                                              << "修改时间");
    resultTree->setSortingEnabled(true);
    resultTree->setAlternatingRowColors(true);
    resultTree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);

    QHBoxLayout *progressLayout = new QHBoxLayout;
    statusLabel = new QLabel("准备搜索...", this);
    progressBar = new QProgressBar(this);
    progressBar->setVisible(false);
    progressBar->setRange(0, 0);
    progressLayout->addWidget(statusLabel);
    progressLayout->addWidget(progressBar);

    mainLayout->addLayout(searchLayout);
    mainLayout->addWidget(resultTree);
    mainLayout->addLayout(progressLayout);

    // 连接信号
    connect(searchButton, &QPushButton::clicked, this, &SearchDialog::on_searchButton_clicked);
    connect(resultTree, &QTreeWidget::itemDoubleClicked, this, &SearchDialog::on_itemDoubleClicked);

    // 初始化线程和worker
    searchThread = new QThread(this);
    worker = new SearchWorker();
    worker->moveToThread(searchThread);

    connect(this,
            static_cast<void (SearchDialog::*)(const QString &, const QString &, bool)>(
                &SearchDialog::startSearch),
            worker,
            &SearchWorker::doSearch);

    connect(searchThread, &QThread::finished, worker, &QObject::deleteLater);

    connect(worker, &SearchWorker::fileFound, this, &SearchDialog::onFileFound);
    connect(worker, &SearchWorker::finished, this, &SearchDialog::onSearchFinished);
    connect(worker, &SearchWorker::progress, this, &SearchDialog::onSearchProgress);
    connect(keywordEdit, &QLineEdit::returnPressed, this, &SearchDialog::startSearchByKey);

    searchThread->start();
}

SearchDialog::~SearchDialog()
{
    searchThread->quit();
    searchThread->wait();
}

void SearchDialog::setStartPath(const QString &path)
{
    startPath = path;
}

void SearchDialog::on_searchButton_clicked()
{
    QString keyword = keywordEdit->text().trimmed();
    if (keyword.isEmpty()) {
        QMessageBox::information(this, "提示", "请输入搜索关键词。");
        return;
    }

    resultTree->clear();
    statusLabel->setText("正在搜索...");
    progressBar->setVisible(true);
    progressBar->setValue(0);
    emit startSearch(startPath, keyword, true); // 递归搜索
}

void SearchDialog::onFileFound(const QString &filePath)
{
    QFileInfo info(filePath);
    QTreeWidgetItem *item = new QTreeWidgetItem(resultTree);
    item->setText(0, info.fileName());
    item->setText(1, info.absolutePath());
    QString sizeStr;
    if (info.size() < 1024)
        sizeStr = QString::number(info.size()) + " B";
    else if (info.size() < 1024 * 1024)
        sizeStr = QString::number(info.size() / 1024.0, 'f', 1) + " KB";
    else
        sizeStr = QString::number(info.size() / 1024.0 / 1024.0, 'f', 1) + " MB";

    item->setText(2, sizeStr);
    item->setText(3, info.lastModified().toString("yyyy-MM-dd hh:mm"));
    item->setData(0, Qt::UserRole, filePath); // 存储完整路径
}

void SearchDialog::onSearchFinished()
{
    progressBar->setVisible(false);
    // 可以显示状态信息，但这里没有statusBar，可以用对话框标题临时显示
    setWindowTitle(QString("搜索完成，找到 %1 个文件").arg(resultTree->topLevelItemCount()));
}

void SearchDialog::onSearchProgress(int fileCount)
{
    statusLabel->setText(QString("已找到 %1 个文件...").arg(fileCount));
}

void SearchDialog::on_itemDoubleClicked(QTreeWidgetItem *item, int column)
{
    QString filePath = item->data(0, Qt::UserRole).toString();
    emit jumpToFile(filePath);
    accept(); // 关闭对话框
}

void SearchDialog::setKeyword(const QString &keyword)
{
    keywordEdit->setText(keyword);
}

void SearchDialog::startSearchByKey()
{
    on_searchButton_clicked(); // 直接触发搜索
}
