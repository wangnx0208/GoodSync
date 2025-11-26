#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QProcess>
#include <QTimer>
#include <QTableWidgetItem>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_stopSyncBtn_clicked();
    void readSyncOutput();
    void syncFinished(int exitCode);
    void updateProgress();
    void checkScheduledTasks();  // 检查定时任务
    // 任务管理
    void on_createTaskBtn_clicked();
    void on_refreshTasksBtn_clicked();
    void on_editTaskBtn_clicked();
    void on_runTaskBtn_clicked();
    void on_deleteTaskBtn_clicked();
    // 任务操作
    void on_previewBtn_clicked();
    void on_analyzeConflictsBtn_clicked();
    // 冲突处理
    void on_applyPlanBtn_clicked();
    void on_previewPlanBtn_clicked();
    // 其他功能
    void on_restoreBtn_clicked();
    void on_loadReportBtn_clicked();
    void on_exportCsvBtn_clicked();
    void on_exportJsonBtn_clicked();
    void on_settingsBtn_clicked();
    void showFileTableContextMenu(const QPoint &pos);
    // 界面导航
    void on_backBtn_clicked();
    void onTaskTableDoubleClicked(const QModelIndex &index);

private:
    Ui::MainWindow *ui;
    QProcess *syncProcess;
    QTimer *progressTimer;
    QTimer *scheduleTimer;  // 定时调度器
    bool isSyncing;
    bool isPreviewing; // 标记当前是否为预览模式
    QString currentTaskName;
    QMap<QString, QDateTime> lastRunTime;  // 记录每个任务的上次执行时间

    void initUI();
    void loadLogHistory();
    QString getActionIcon(const QString &action);
    void listTasks();
    // 界面切换函数
    void showTaskList();
    void showTaskDetail(const QString &taskName);
    void loadTaskInfo(const QString &taskName);
    void executeConflictResolution(const QString &taskName);
};
#endif // MAINWINDOW_H

