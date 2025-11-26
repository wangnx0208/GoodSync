#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "taskeditordialog.h"
#include "settingsdialog.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QSettings>
#include <QInputDialog>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QTime>
#include <QComboBox>
#include <QMenu>
#include <QDesktopServices>
#include <QUrl>

// forward declaration
static QStringList buildPlanItemsFromTable(Ui::MainWindow* ui);

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
    ui->setupUi(this);

    // 初始化成员变量
    syncProcess = new QProcess(this);
    progressTimer = new QTimer(this);
    scheduleTimer = new QTimer(this);
    isSyncing = false;
    isPreviewing = false;

    // 连接信号槽
    syncProcess->setProcessChannelMode(QProcess::MergedChannels);
    connect(syncProcess, &QProcess::readyReadStandardOutput, this, &MainWindow::readSyncOutput);
    connect(syncProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &MainWindow::syncFinished);
    connect(progressTimer, &QTimer::timeout, this, &MainWindow::updateProgress);
    connect(syncProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError err){
        Q_UNUSED(err);
        QMessageBox::warning(this, "进程错误", QString("无法启动或运行 fsyncpro: %1").arg(syncProcess->errorString()));
        ui->statusLabel->setText("同步失败");
        ui->stopSyncBtn->setVisible(false);
    });
    
    // 连接任务表格双击信号
    connect(ui->taskTable, &QTableWidget::doubleClicked, this, &MainWindow::onTaskTableDoubleClicked);

    // 加载QSS样式表
    QFile styleFile(":/gui/styles.qss");
    if (!styleFile.exists()) {
        styleFile.setFileName(QCoreApplication::applicationDirPath() + "/../src/gui/styles.qss");
    }
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QString styleSheet = QLatin1String(styleFile.readAll());
        setStyleSheet(styleSheet);
        styleFile.close();
    }
    
    // 初始化界面
    initUI();
    loadLogHistory();
}

void MainWindow::on_settingsBtn_clicked() {
    SettingsDialog dlg(this);
    dlg.exec();
}

void MainWindow::listTasks() {
    if (!ui->taskTable) return;
    ui->taskTable->setRowCount(0);
    QDir().mkpath("tasks");
    QDir dir("tasks");
    const QStringList files = dir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
    for (const QString &f : files) {
        QFile jf(dir.filePath(f));
        QString name = QFileInfo(f).completeBaseName();
        QString srcDir = "-";
        QString tgtDir = "-";
        QString lastSync = "-";
        QString mode = "-";
        
        if (jf.open(QIODevice::ReadOnly)) {
            QJsonParseError err; QJsonDocument doc = QJsonDocument::fromJson(jf.readAll(), &err);
            jf.close();
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                QJsonObject obj = doc.object();
                srcDir = obj.value("source").toString(); // 字段名是 source
                tgtDir = obj.value("target").toString(); // 字段名是 target
                lastSync = obj.value("lastSync").toString();
                
                // 读取同步模式
                bool twoWay = (obj.value("two_way").toInt(0) != 0);
                mode = twoWay ? "双向" : "单向";
                
                // 缩短路径显示
                if (srcDir.length() > 40) {
                    srcDir = "..." + srcDir.right(37);
                }
                if (tgtDir.length() > 40) {
                    tgtDir = "..." + tgtDir.right(37);
                }
                if (lastSync.isEmpty()) lastSync = "-";
            }
        }
        
        int row = ui->taskTable->rowCount();
        ui->taskTable->insertRow(row);
        ui->taskTable->setItem(row, 0, new QTableWidgetItem(name));
        ui->taskTable->setItem(row, 1, new QTableWidgetItem(srcDir));
        ui->taskTable->setItem(row, 2, new QTableWidgetItem(tgtDir));
        ui->taskTable->setItem(row, 3, new QTableWidgetItem(mode));
        ui->taskTable->setItem(row, 4, new QTableWidgetItem(lastSync));
        
        // 如果是当前运行的任务，高亮显示
        if (!currentTaskName.isEmpty() && currentTaskName == name && isSyncing) {
            for (int col = 0; col < 4; ++col) {
                if (ui->taskTable->item(row, col)) {
                    ui->taskTable->item(row, col)->setBackground(QColor(220, 255, 220));
                }
            }
        }
    }
}

void MainWindow::on_createTaskBtn_clicked() {
    QString name = QInputDialog::getText(this, "创建任务", "任务名称:");
    if (name.trimmed().isEmpty()) return;

    // 检查任务是否已存在
    QDir().mkpath("tasks");
    QString filePath = QString("tasks/%1.json").arg(name);
    if (QFile::exists(filePath)) {
        QMessageBox::warning(this, "错误", "任务名称已存在，请使用其他名称");
        return;
    }

    // 创建默认任务配置
    QJsonObject obj;
    obj["taskName"] = name;
    obj["source"] = "";
    obj["target"] = "";
    obj["two_way"] = 0;
    obj["strategy"] = 0;  // 0=newer, 1=left, 2=right
    obj["filters"] = "";
    obj["ignore_hidden"] = 0;
    obj["schedule"] = "manual";
    obj["versionKeepDays"] = 2;

    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "错误", "无法创建任务文件");
        return;
    }
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    f.close();

    // 刷新任务列表
    listTasks();

    // 自动打开编辑对话框
    TaskEditorDialog dlg(filePath, this);
    if (dlg.exec() == QDialog::Accepted) {
        QMessageBox::information(this, "提示", "任务已创建并保存");
        listTasks();
    } else {
        // 如果用户取消，删除刚创建的任务文件
        QFile::remove(filePath);
        listTasks();
    }
}

void MainWindow::on_refreshTasksBtn_clicked() { listTasks(); }

void MainWindow::on_editTaskBtn_clicked() {
    if (!ui->taskTable || ui->taskTable->currentRow() < 0) {
        QMessageBox::information(this, "提示", "请先在任务列表中选择一个任务");
        return;
    }
    const int row = ui->taskTable->currentRow();
    const QString name = ui->taskTable->item(row, 0) ? ui->taskTable->item(row,0)->text() : QString();
    if (name.isEmpty()) return;
    const QString file = QString("tasks/%1.json").arg(name);
    TaskEditorDialog dlg(file, this);
    if (dlg.exec() == QDialog::Accepted) {
        QMessageBox::information(this, "提示", "任务已保存");
        listTasks();
    }
}

void MainWindow::on_runTaskBtn_clicked() {
    // 在任务详情视图中，使用 currentTaskName
    QString taskName;
    if (!currentTaskName.isEmpty()) {
        // 已经在详情界面，使用当前任务名
        taskName = currentTaskName;
    } else if (ui->taskTable && ui->taskTable->currentRow() >= 0) {
        // 在任务列表界面，从表格获取任务名
        const int row = ui->taskTable->currentRow();
        taskName = ui->taskTable->item(row, 0) ? ui->taskTable->item(row, 0)->text() : QString();
    }
    
    if (taskName.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择一个任务");
        return;
    }
    
    if (isSyncing) {
        QMessageBox::information(this, "提示", "当前有同步在进行，请先停止");
        return;
    }
    
    currentTaskName = taskName;

    ui->fileTable->setRowCount(0);
    ui->progressBar->setValue(0);
    ui->statusLabel->setText("同步中...");
    ui->stopSyncBtn->setVisible(true);
    isSyncing = true;

    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef _WIN32
    QString program = appDir + "/fsyncpro.exe";
#else
    QString program = appDir + "/fsyncpro";
#endif
    QStringList args;
    args << "-R" << taskName;
    {
        QSettings s("GoodSync", "GoodSyncApp");
        int thr = s.value("runtime/concurrency", 4).toInt();
        if (thr > 0) { args << "--threads" << QString::number(thr); }
    }
    args << "-g";
    syncProcess->setWorkingDirectory(appDir);
    syncProcess->start(program, args);
    progressTimer->start(1000);
}

void MainWindow::on_previewPlanBtn_clicked() {
    if (!ui->conflictTable || ui->conflictTable->rowCount() == 0) {
        QMessageBox::information(this, "提示", "没有需要预览的冲突");
        return;
    }
    
    QString preview = "冲突解决预览：\n\n";
    
    for (int row = 0; row < ui->conflictTable->rowCount(); ++row) {
        QString fileName = ui->conflictTable->item(row, 0)->text();
        QString recommendation = ui->conflictTable->item(row, 3) ? ui->conflictTable->item(row, 3)->text() : "";
        QComboBox *strategyBox = qobject_cast<QComboBox*>(ui->conflictTable->cellWidget(row, 4));
        if (!strategyBox) continue;
        
        QString strategy = strategyBox->currentText();
        preview += QString("%1. %2\n   推荐：%3\n   策略：%4\n\n")
            .arg(row + 1).arg(fileName).arg(recommendation).arg(strategy);
    }
    
    QMessageBox::information(this, "预览冲突解决计划", preview);
}

void MainWindow::on_deleteTaskBtn_clicked() {
    if (!ui->taskTable || ui->taskTable->currentRow() < 0) {
        QMessageBox::information(this, "提示", "请先在任务列表中选择一个任务");
        return;
    }
    const int row = ui->taskTable->currentRow();
    const QString name = ui->taskTable->item(row,0) ? ui->taskTable->item(row,0)->text() : QString();
    if (name.isEmpty()) return;
    const QString file = QString("tasks/%1.json").arg(name);
    if (QMessageBox::question(this, "删除确认", QString("删除任务文件 %1 ?").arg(file)) != QMessageBox::Yes) return;
    QFile::remove(file);
    listTasks();
}

void MainWindow::on_previewBtn_clicked() {
    // 在任务详情视图中，使用 currentTaskName
    if (currentTaskName.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择一个任务");
        return;
    }
    if (isSyncing) {
        QMessageBox::information(this, "提示", "当前有同步在进行，请先停止");
        return;
    }
    
    ui->fileTable->setRowCount(0);
    ui->progressBar->setValue(0);
    ui->statusLabel->setText("预览中...");
    ui->tabWidget->setCurrentIndex(0); // 切换到预览结果标签页
    ui->stopSyncBtn->setVisible(true);
    isSyncing = true;
    isPreviewing = true; // 标记为预览模式
    
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef _WIN32
    QString program = appDir + "/fsyncpro.exe";
#else
    QString program = appDir + "/fsyncpro";
#endif
    QStringList args;
    args << "-R" << currentTaskName << "-n"; // -n 表示 dry-run，只预览不执行
    {
        QSettings s("GoodSync", "GoodSyncApp");
        int thr = s.value("runtime/concurrency", 4).toInt();
        if (thr > 0) args << "--threads" << QString::number(thr);
    }
    
    syncProcess->start(program, args);
    if (!syncProcess->waitForStarted(3000)) {
        ui->statusLabel->setText("⚠ 启动失败");
        ui->stopSyncBtn->setVisible(false);
        isSyncing = false;
        QMessageBox::critical(this, "错误", "无法启动 fsyncpro.exe");
        return;
    }
}

void MainWindow::on_analyzeConflictsBtn_clicked() {
    // 在任务详情视图中，使用 currentTaskName
    if (currentTaskName.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择一个任务");
        return;
    }
    
    // 读取任务配置检查是否为双向同步
    const QString file = QString("tasks/%1.json").arg(currentTaskName);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "警告", "无法读取任务配置");
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    QJsonObject obj = doc.object();
    bool twoWay = (obj.value("two_way").toInt(0) != 0); // 字段名是 two_way，值为整数
    
    if (!twoWay) {
        QMessageBox::information(this, "提示", "当前任务不是双向同步模式，无需分析冲突");
        return;
    }
    
    ui->conflictTable->setRowCount(0);
    ui->statusLabel->setText("分析冲突中...");
    ui->tabWidget->setCurrentIndex(1); // 切换到冲突处理标签页
    
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef _WIN32
    QString program = appDir + "/fsyncpro.exe";
#else
    QString program = appDir + "/fsyncpro";
#endif
    QStringList args;
    args << "-R" << currentTaskName << "-C"; // -C 表示检测冲突
    
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForFinished(30000)) {
        ui->statusLabel->setText("⚠ 超时");
        QMessageBox::critical(this, "错误", "冲突分析超时");
        return;
    }
    
    QString output = QString::fromUtf8(proc.readAllStandardOutput());
    QString errOutput = QString::fromUtf8(proc.readAllStandardError());
    int exitCode = proc.exitCode();
    QStringList lines = output.split("\n", Qt::SkipEmptyParts);
    
    // 添加调试输出到日志
    ui->logTextEdit->append("=== 冲突分析输出 ===");
    ui->logTextEdit->append("命令: " + program + " " + args.join(" "));
    ui->logTextEdit->append("退出码: " + QString::number(exitCode));
    ui->logTextEdit->append("\n--- 标准输出 ---");
    ui->logTextEdit->append(output);
    if (!errOutput.isEmpty()) {
        ui->logTextEdit->append("\n--- 错误输出 ---");
        ui->logTextEdit->append(errOutput);
    }
    ui->logTextEdit->append("===================\n");
    
    ui->conflictTable->setRowCount(0);
    for (const QString &line : lines) {
        // 输出格式：[CONFLICT] 左侧路径 | 右侧路径
        if (line.contains("[CONFLICT]")) {
            // 提取方括号后的内容
            int idx = line.indexOf("]");
            if (idx == -1) continue;
            
            QString paths = line.mid(idx + 1).trimmed(); // 获取路径部分
            QStringList parts = paths.split("|"); // 按竖线分割
            
            if (parts.size() == 2) {
                QString leftPath = parts[0].trimmed();
                QString rightPath = parts[1].trimmed();
                
                int r = ui->conflictTable->rowCount();
                ui->conflictTable->insertRow(r);
                
                // 提取文件名作为显示
                QString fileName = QFileInfo(leftPath).fileName();
                
                // 列0：文件名
                QTableWidgetItem *fileItem = new QTableWidgetItem(fileName);
                fileItem->setToolTip(leftPath); // 悬停显示完整路径
                ui->conflictTable->setItem(r, 0, fileItem);
                
                // 列1：左侧完整路径
                QTableWidgetItem *leftItem = new QTableWidgetItem(leftPath);
                leftItem->setToolTip(leftPath);
                ui->conflictTable->setItem(r, 1, leftItem);
                
                // 列2：右侧完整路径
                QTableWidgetItem *rightItem = new QTableWidgetItem(rightPath);
                rightItem->setToolTip(rightPath);
                ui->conflictTable->setItem(r, 2, rightItem);
                
                // 列3：推荐（比较文件修改时间）
                QString recommendation = "";
                QFileInfo leftInfo(leftPath);
                QFileInfo rightInfo(rightPath);
                
                if (leftInfo.exists() && rightInfo.exists()) {
                    QDateTime leftTime = leftInfo.lastModified();
                    QDateTime rightTime = rightInfo.lastModified();
                    
                    if (leftTime > rightTime) {
                        recommendation = "← 左侧较新";
                    } else if (rightTime > leftTime) {
                        recommendation = "右侧较新 →";
                    } else {
                        recommendation = "时间相同";
                    }
                    
                    // 添加时间戳提示
                    QString timeInfo = QString("左侧: %1\n右侧: %2")
                        .arg(leftTime.toString("yyyy-MM-dd HH:mm:ss"))
                        .arg(rightTime.toString("yyyy-MM-dd HH:mm:ss"));
                    
                    QTableWidgetItem *recItem = new QTableWidgetItem(recommendation);
                    recItem->setToolTip(timeInfo);
                    recItem->setTextAlignment(Qt::AlignCenter);
                    ui->conflictTable->setItem(r, 3, recItem);
                } else {
                    QTableWidgetItem *recItem = new QTableWidgetItem("无法判断");
                    recItem->setTextAlignment(Qt::AlignCenter);
                    ui->conflictTable->setItem(r, 3, recItem);
                }
                
                // 列4：策略选择下拉框
                QComboBox *cb = new QComboBox();
                cb->addItems({"使用左侧", "使用右侧", "使用较新"});
                cb->setCurrentIndex(2); // 默认使用较新
                ui->conflictTable->setCellWidget(r, 4, cb);
            }
        }
    }
    
    ui->statusLabel->setText(QString("发现 %1 个冲突").arg(ui->conflictTable->rowCount()));
    if (ui->conflictTable->rowCount() == 0) {
        QMessageBox::information(this, "提示", "未发现冲突");
    } else {
        QMessageBox::information(this, "冲突分析", 
                                QString("检测到 %1 个冲突文件\n请在表格中为每个冲突选择处理策略，然后点击\"执行计划\"")
                                .arg(ui->conflictTable->rowCount()));
    }
}

MainWindow::~MainWindow() {
    if (isSyncing) on_stopSyncBtn_clicked();
    delete ui;
    delete syncProcess;
    delete progressTimer;
}

void MainWindow::initUI() {
    setWindowTitle("GoodSync - 文件同步工具");
    
    // 确保从任务列表页面开始
    ui->stackedWidget->setCurrentIndex(0);
    
    ui->fileTable->setColumnCount(4);
    ui->fileTable->setHorizontalHeaderLabels({"时间", "操作", "文件路径", "状态"});
    ui->fileTable->horizontalHeader()->setStretchLastSection(true);
    ui->progressBar->setValue(0);
    ui->statusLabel->setText("就绪");
    ui->stopSyncBtn->setVisible(false);
    
    // 连接右键菜单
    connect(ui->fileTable, &QTableWidget::customContextMenuRequested,
            this, &MainWindow::showFileTableContextMenu);

    // 任务表初始化
    if (ui->taskTable) {
        ui->taskTable->setColumnCount(5);
        ui->taskTable->setHorizontalHeaderLabels({"任务名称", "源目录", "目标目录", "同步模式", "上次同步"});
        ui->taskTable->horizontalHeader()->setStretchLastSection(true);
        ui->taskTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        ui->taskTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
        ui->taskTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
        ui->taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        ui->taskTable->setSelectionMode(QAbstractItemView::SingleSelection);
    }
    listTasks();
    
    // 启动定时调度器，每分钟检查一次定时任务
    connect(scheduleTimer, &QTimer::timeout, this, &MainWindow::checkScheduledTasks);
    scheduleTimer->start(60000);  // 60秒

    // 冲突表初始化
    if (ui->conflictTable) {
        ui->conflictTable->setColumnCount(5);
        ui->conflictTable->setHorizontalHeaderLabels({"文件名", "左侧路径", "右侧路径", "推荐", "处理策略"});
        ui->conflictTable->horizontalHeader()->setStretchLastSection(true);
        ui->conflictTable->setColumnWidth(0, 200); // 文件名列
        ui->conflictTable->setColumnWidth(1, 250); // 左侧路径
        ui->conflictTable->setColumnWidth(2, 250); // 右侧路径
        ui->conflictTable->setColumnWidth(3, 100); // 推荐
    }
}

// 生成带后缀的新文件名：name (side-YYYYmmdd-HHMMSS).ext
static QString makeWithSuffix(const QString& basePath, const QString& side) {
    QFileInfo fi(basePath);
    const QString name = fi.completeBaseName();
    const QString ext = fi.completeSuffix();
    const QString dir = fi.path();
    const QString ts = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString newName = ext.isEmpty()
        ? QString("%1 (%2-%3)").arg(name, side, ts)
        : QString("%1 (%2-%3).%4").arg(name, side, ts, ext);
    return QDir(dir).filePath(newName);
}

// 将冲突表按每行策略生成计划 items
static QStringList buildPlanItemsFromTable(Ui::MainWindow* ui) {
    QStringList items;
    if (!ui->conflictTable) return items;
    const int rows = ui->conflictTable->rowCount();
    for (int r = 0; r < rows; ++r) {
        // 列1：左侧路径，列2：右侧路径
        const QString leftPath = ui->conflictTable->item(r, 1) ? ui->conflictTable->item(r, 1)->text() : QString();
        const QString rightPath = ui->conflictTable->item(r, 2) ? ui->conflictTable->item(r, 2)->text() : QString();
        
        if (leftPath.isEmpty() || rightPath.isEmpty()) continue;
        
        // 获取用户选择的策略
        QString rowStrategy = "";
        if (QWidget* w = ui->conflictTable->cellWidget(r, 3)) {
            if (auto* cb = qobject_cast<QComboBox*>(w)) {
                rowStrategy = cb->currentText();
            }
        }
        
        // 根据策略生成操作项
        if (rowStrategy == "使用左侧") {
            // 将左侧文件复制到右侧（覆盖右侧）
            items << QString("    { \"action\": \"MOD\", \"src\": \"%1\", \"dst\": \"%2\" }").arg(leftPath, rightPath);
        } else if (rowStrategy == "使用右侧") {
            // 将右侧文件复制到左侧（覆盖左侧）
            items << QString("    { \"action\": \"MOD\", \"src\": \"%1\", \"dst\": \"%2\" }").arg(rightPath, leftPath);
        } else if (rowStrategy == "使用较新") {
            // fsyncpro 会自动比较时间戳
            items << QString("    { \"action\": \"SYNC_NEWER\", \"left\": \"%1\", \"right\": \"%2\" }").arg(leftPath, rightPath);
        }
        // 如果没有选择策略或选择了其他，则跳过
    }
    return items;
}

void MainWindow::on_applyPlanBtn_clicked() {
    if (currentTaskName.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择一个任务");
        return;
    }
    
    if (!ui->conflictTable || ui->conflictTable->rowCount() == 0) {
        QMessageBox::information(this, "提示", "没有需要解决的冲突");
        return;
    }
    
    int ret = QMessageBox::question(this, "确认", 
                                     QString("确定要执行冲突解决计划吗？\n将处理 %1 个冲突文件")
                                     .arg(ui->conflictTable->rowCount()),
                                     QMessageBox::Yes | QMessageBox::No);
    if (ret == QMessageBox::Yes) {
        executeConflictResolution(currentTaskName);
    }
}

void MainWindow::on_stopSyncBtn_clicked() {
    if (syncProcess->state() == QProcess::Running) {
        syncProcess->kill();
    }
    isSyncing = false;
    ui->statusLabel->setText("已停止");
    ui->stopSyncBtn->setVisible(false);
    progressTimer->stop();
}

void MainWindow::readSyncOutput() {
    QByteArray output = syncProcess->readAllStandardOutput();
    const QStringList lines = QString::fromUtf8(output).split('\n', Qt::SkipEmptyParts);
    QRegularExpression re(R"(\[(NEW|MOD|DEL)\]\s+(.*))");
    QRegularExpression reProg(R"(^PROGRESS\s+(\d+)/(\d+)$)");
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;

        // 精确进度解析
        QRegularExpressionMatch mp = reProg.match(line);
        if (mp.hasMatch()) {
            bool ok1=false, ok2=false; int done = mp.captured(1).toInt(&ok1); int total = mp.captured(2).toInt(&ok2);
            if (ok1 && ok2 && total>0) {
                int pct = int(double(done) / double(total) * 100.0);
                ui->progressBar->setValue(qBound(0, pct, 100));
                ui->statusLabel->setText(QString("进行中：%1/%2").arg(done).arg(total));
            }
            ui->logTextEdit->append(line);
            continue;
        }

        QRegularExpressionMatch match = re.match(line);
        if (match.hasMatch()) {
            const QString action = match.captured(1);
            const QString path = match.captured(2);
            const QString status = "处理中";

            int row = ui->fileTable->rowCount();
            ui->fileTable->insertRow(row);
            ui->fileTable->setItem(row, 0, new QTableWidgetItem(
                QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")));
            ui->fileTable->setItem(row, 1, new QTableWidgetItem(
                action == "NEW" ? "新增" : action == "MOD" ? "修改" : "删除"));
            // 列2显示原始文本，同时在 UserRole 存储用于恢复的完整目标路径（优先右侧）
            QTableWidgetItem* pit = new QTableWidgetItem(path);
            QString cand = path.contains(" -> ") ? path.section(" -> ", 1, 1).trimmed() : path.trimmed();
            pit->setData(Qt::UserRole, cand);
            ui->fileTable->setItem(row, 2, pit);
            ui->fileTable->setItem(row, 3, new QTableWidgetItem(status));
        }

        ui->logTextEdit->append(line);
    }
}

void MainWindow::on_restoreBtn_clicked() {
    QSettings s("GoodSync", "GoodSyncApp");
    QString startFileDir;

    // 第一步：选择定位方式
    QStringList locationChoices;
    locationChoices << "从任务选择" << "直接浏览目录" << "使用上次位置";
    bool ok = false;
    QString locationMethod = QInputDialog::getItem(this, "选择定位方式", 
        "如何定位备份目录？", locationChoices, 0, false, &ok);
    if (!ok) return;

    if (locationMethod == "从任务选择") {
        // 获取所有任务列表
        QDir dir("tasks");
        QStringList taskFiles = dir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
        if (taskFiles.isEmpty()) {
            QMessageBox::information(this, "提示", "没有可用的任务");
            return;
        }

        QStringList taskNames;
        for (const QString &f : taskFiles) {
            taskNames << QFileInfo(f).completeBaseName();
        }

        QString selectedTask = QInputDialog::getItem(this, "选择任务", 
            "选择要恢复备份的任务：", taskNames, 0, false, &ok);
        if (!ok || selectedTask.isEmpty()) return;

        // 读取任务配置
        QFile tf(QString("tasks/%1.json").arg(selectedTask));
        if (tf.open(QIODevice::ReadOnly)) {
            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(tf.readAll(), &err);
            tf.close();
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                QJsonObject obj = doc.object();
                
                // 询问从源目录还是目标目录恢复
                QStringList sideChoices;
                sideChoices << "目标目录" << "源目录";
                QString sideChoice = QInputDialog::getItem(this, "选择目录", 
                    "从哪个目录寻找备份？", sideChoices, 0, false, &ok);
                if (!ok) return;

                QString baseDir;
                if (sideChoice == "目标目录") {
                    baseDir = obj.value("target").toString();
                } else {
                    baseDir = obj.value("source").toString();
                }

                if (!baseDir.isEmpty()) {
                    const QString verDir = QDir(baseDir).filePath(".versions");
                    startFileDir = QDir(verDir).exists() ? verDir : baseDir;
                }
            }
        }
    } else if (locationMethod == "直接浏览目录") {
        // 直接让用户选择目录
        startFileDir = QFileDialog::getExistingDirectory(this, "选择备份目录", 
            s.value("runtime/lastRestoreDir", QDir::homePath()).toString());
        if (startFileDir.isEmpty()) return;
    } else {
        // 使用上次位置
        startFileDir = s.value("runtime/lastRestoreDir").toString();
    }

    if (startFileDir.isEmpty()) {
        startFileDir = QDir::homePath();
    }
    // 若起始目录下没有任何 .bak，给出提示；若有，则提供快速选择以规避平台对话框过滤差异
    QString directPick;
    {
        QDir chk(startFileDir);
        QStringList bakList = chk.entryList(QStringList() << "*.bak", QDir::Files | QDir::Hidden | QDir::Readable);
        if (bakList.isEmpty()) {
            QMessageBox::information(this, "提示", QString("目录中未发现任何 .bak 文件：\n%1\n请切换到包含备份的 .versions 目录或选择另一侧目录。").arg(startFileDir));
        } else {
            QStringList fulls; for (const QString& f : bakList) fulls << chk.filePath(f);
            bool ok=false;
            const QString pick = QInputDialog::getItem(this, "选择备份文件", "在当前目录中选择：", fulls, 0, false, &ok);
            if (ok && !pick.isEmpty()) directPick = pick;
        }
    }
    QFileDialog bakDlg(this, "选择备份文件", startFileDir);
    bakDlg.setNameFilters({"Backup (*.bak)"});
    bakDlg.selectNameFilter("Backup (*.bak)");
    bakDlg.setFileMode(QFileDialog::ExistingFile);
    bakDlg.setOption(QFileDialog::DontUseNativeDialog, true);
    bakDlg.setFilter(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot | QDir::Readable);
    bakDlg.setDirectory(startFileDir);
    QString bak;
    if (!directPick.isEmpty()) {
        bak = directPick;
    } else {
        if (bakDlg.exec() != QDialog::Accepted) return;
        bak = bakDlg.selectedFiles().isEmpty()? QString() : bakDlg.selectedFiles().first();
    }
    if (bak.isEmpty()) return;
    // 记住下次起始目录
    s.setValue("runtime/lastRestoreDir", QFileInfo(bak).dir().path());
    QFileDialog tgtDlg(this, "选择恢复到的目标文件", QString());
    tgtDlg.setAcceptMode(QFileDialog::AcceptSave);
    if (tgtDlg.exec() != QDialog::Accepted) return;
    const QString tgt = tgtDlg.selectedFiles().isEmpty()? QString() : tgtDlg.selectedFiles().first();
    if (tgt.isEmpty()) return;

    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef _WIN32
    QString program = appDir + "/fsyncpro.exe";
#else
    QString program = appDir + "/fsyncpro";
#endif
    if (isSyncing) on_stopSyncBtn_clicked();
    ui->statusLabel->setText("恢复中...");
    ui->stopSyncBtn->setVisible(true);
    isSyncing = true;

    QStringList args;
    args << "--restore" << bak << "--to" << tgt << "-g";
    syncProcess->setWorkingDirectory(appDir);
    syncProcess->start(program, args);
    progressTimer->start(500);
}

void MainWindow::on_loadReportBtn_clicked() {
    QString file = QFileDialog::getOpenFileName(this, "加载差异报告JSON", QString(), "JSON (*.json)");
    if (file.isEmpty()) return;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, "错误", "无法读取报告文件"); return; }
    QByteArray data = f.readAll(); f.close();
    QJsonParseError err; QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) { QMessageBox::warning(this, "错误", "报告格式不正确"); return; }
    QJsonObject obj = doc.object(); QJsonArray items = obj.value("items").toArray();
    ui->fileTable->setRowCount(0);
    for (const QJsonValue &v : items) {
        if (!v.isObject()) continue; QJsonObject it = v.toObject();
        QString action = it.value("action").toString();
        QString src = it.value("src").toString();
        QString dst = it.value("dst").toString();
        QString path = it.value("path").toString();
        int row = ui->fileTable->rowCount(); ui->fileTable->insertRow(row);
        ui->fileTable->setItem(row, 0, new QTableWidgetItem(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")));
        ui->fileTable->setItem(row, 1, new QTableWidgetItem(action=="NEW"?"新增":action=="MOD"?"修改":action=="DEL"?"删除":"未知"));
        if (action == "DEL") ui->fileTable->setItem(row, 2, new QTableWidgetItem(path));
        else ui->fileTable->setItem(row, 2, new QTableWidgetItem(QString("%1 -> %2").arg(src, dst)));
        ui->fileTable->setItem(row, 3, new QTableWidgetItem("报告"));
    }
    ui->statusLabel->setText("已加载报告");
}

void MainWindow::on_exportCsvBtn_clicked() {
    QString file = QFileDialog::getSaveFileName(this, "导出CSV", QString(), "CSV (*.csv)");
    if (file.isEmpty()) return;
    
    // 确保文件有.csv后缀
    if (!file.endsWith(".csv", Qt::CaseInsensitive)) {
        file += ".csv";
    }
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) { QMessageBox::warning(this, "错误", "无法写入CSV"); return; }
    QTextStream out(&f);
    int rows = ui->fileTable->rowCount(); int cols = ui->fileTable->columnCount();
    // header
    QStringList headers; for (int c=0;c<cols;++c) headers << ui->fileTable->horizontalHeaderItem(c)->text();
    out << headers.join(',') << "\n";
    for (int r=0;r<rows;++r) {
        QStringList cells;
        for (int c=0;c<cols;++c) {
            QTableWidgetItem* it = ui->fileTable->item(r,c);
            QString v = it? it->text():QString();
            if (v.contains(',')) v = '"' + v + '"';
            cells << v;
        }
        out << cells.join(',') << "\n";
    }
    f.close();
    QMessageBox::information(this, "提示", "已导出CSV");
}

void MainWindow::on_exportJsonBtn_clicked() {
    QString file = QFileDialog::getSaveFileName(this, "导出JSON报告", QString(), "JSON (*.json)");
    if (file.isEmpty()) return;
    
    // 确保文件有.json后缀
    if (!file.endsWith(".json", Qt::CaseInsensitive)) {
        file += ".json";
    }
    
    QJsonArray items;
    int rows = ui->fileTable->rowCount();
    
    for (int r = 0; r < rows; ++r) {
        QTableWidgetItem* actionItem = ui->fileTable->item(r, 1);
        QTableWidgetItem* pathItem = ui->fileTable->item(r, 2);
        
        if (!actionItem || !pathItem) continue;
        
        QString actionText = actionItem->text();
        QString pathText = pathItem->text();
        
        QJsonObject item;
        
        // 转换操作类型
        if (actionText == "新增") {
            item["action"] = "NEW";
        } else if (actionText == "修改") {
            item["action"] = "MOD";
        } else if (actionText == "删除") {
            item["action"] = "DEL";
        } else {
            continue; // 跳过未知类型
        }
        
        // 解析路径
        if (item["action"].toString() == "DEL") {
            // 删除操作只有一个路径
            item["path"] = pathText;
        } else {
            // 新增和修改操作有 src -> dst 格式
            if (pathText.contains(" -> ")) {
                QStringList parts = pathText.split(" -> ");
                if (parts.size() == 2) {
                    item["src"] = parts[0].trimmed();
                    item["dst"] = parts[1].trimmed();
                }
            } else {
                // 如果没有箭头，可能是单路径
                item["src"] = pathText;
                item["dst"] = pathText;
            }
        }
        
        items.append(item);
    }
    
    QJsonObject root;
    root["total"] = items.size();
    root["items"] = items;
    
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "错误", "无法写入JSON文件");
        return;
    }
    
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    f.close();
    
    QMessageBox::information(this, "提示", QString("已导出 %1 条记录到JSON报告").arg(items.size()));
}

void MainWindow::syncFinished(int exitCode) {
    isSyncing = false;
    progressTimer->stop();
    
    if (exitCode == 0) {
        // 根据是否为预览模式显示不同的完成消息
        if (isPreviewing) {
            ui->statusLabel->setText("预览完成");
        } else {
            ui->statusLabel->setText("同步完成");
        }
        ui->progressBar->setValue(100);
        // 将表格中所有"处理中"标记为"完成"
        int rows = ui->fileTable->rowCount();
        for (int r = 0; r < rows; ++r) {
            QTableWidgetItem* item = ui->fileTable->item(r, 3);
            if (item) {
                if (isPreviewing) {
                    item->setText("预览");
                } else {
                    item->setText("完成");
                }
            }
        }
    } else {
        if (isPreviewing) {
            ui->statusLabel->setText("预览失败");
        } else {
            ui->statusLabel->setText("同步失败");
        }
        int rows = ui->fileTable->rowCount();
        for (int r = 0; r < rows; ++r) {
            QTableWidgetItem* item = ui->fileTable->item(r, 3);
            if (item) item->setText("失败");
        }
    }
    
    // 只有实际同步时才更新 lastSync
    if (!isPreviewing && !currentTaskName.isEmpty()) {
        QString path = QString("tasks/%1.json").arg(currentTaskName);
        QFile f(path);
        QJsonObject obj;
        if (f.open(QIODevice::ReadOnly)) {
            QJsonParseError err; QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
            f.close();
            if (err.error == QJsonParseError::NoError && doc.isObject()) obj = doc.object();
        }
        obj["lastSync"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm");
        QFile w(path);
        if (w.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            w.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
            w.close();
        }
    }
    
    // 重置预览标志
    isPreviewing = false;
    
    listTasks();
    ui->stopSyncBtn->setVisible(false);
    loadLogHistory();
}

void MainWindow::loadLogHistory() {
    QFile file("syncpro.log");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        ui->logTextEdit->setText(file.readAll());
        file.close();
    }
}

void MainWindow::updateProgress() {
    // 估算进度（实际项目中可通过进程间通信获取精确进度）
    int current = ui->progressBar->value();
    if (current < 95) ui->progressBar->setValue(current + 1);
}

// 同步详情表右键菜单
void MainWindow::showFileTableContextMenu(const QPoint &pos) {
    QTableWidgetItem *item = ui->fileTable->itemAt(pos);
    if (!item) return;
    
    int row = item->row();
    QTableWidgetItem *pathItem = ui->fileTable->item(row, 2);
    if (!pathItem) return;
    
    QString fullPath = pathItem->data(Qt::UserRole).toString();
    if (fullPath.isEmpty()) fullPath = pathItem->text();
    
    // 提取实际文件路径（处理 "src -> dst" 格式）
    QString filePath = fullPath;
    if (fullPath.contains(" -> ")) {
        filePath = fullPath.section(" -> ", 1, 1).trimmed();
    }
    
    QMenu contextMenu(tr("文件操作"), this);
    
    // 打开备份目录
    QAction *openBackupDir = contextMenu.addAction(tr("📁 打开备份目录"));
    connect(openBackupDir, &QAction::triggered, [filePath, this]() {
        QFileInfo fi(filePath);
        QString backupDir = fi.dir().filePath(".versions");
        if (!QDir(backupDir).exists()) {
            QMessageBox::information(this, "提示", "备份目录不存在：\n" + backupDir);
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(backupDir));
    });
    
    // 恢复此文件
    QAction *restoreFile = contextMenu.addAction(tr("⏮️ 恢复此文件"));
    connect(restoreFile, &QAction::triggered, [filePath, this]() {
        QFileInfo fi(filePath);
        QString backupDir = fi.dir().filePath(".versions");
        if (!QDir(backupDir).exists()) {
            QMessageBox::information(this, "提示", "备份目录不存在：\n" + backupDir);
            return;
        }
        
        // 列出该文件的所有备份
        QDir dir(backupDir);
        QString baseName = fi.fileName();
        QStringList bakFiles = dir.entryList(
            QStringList() << (baseName + ".*.bak"),
            QDir::Files | QDir::Hidden,
            QDir::Time | QDir::Reversed  // 最新的在前
        );
        
        if (bakFiles.isEmpty()) {
            QMessageBox::information(this, "提示", "没有找到该文件的备份");
            return;
        }
        
        // 快速选择备份
        QStringList fullPaths;
        for (const QString &f : bakFiles) {
            fullPaths << dir.filePath(f);
        }
        
        bool ok;
        QString selectedBak = QInputDialog::getItem(
            this, "选择备份版本", 
            "选择要恢复的版本（最新的在上）：",
            fullPaths, 0, false, &ok
        );
        
        if (!ok || selectedBak.isEmpty()) return;
        
        // 询问恢复到哪里
        int choice = QMessageBox::question(
            this, "恢复选项",
            "恢复到原位置会覆盖当前文件。\n\n"
            "是(Yes): 恢复到原文件位置\n"
            "否(No): 另存为到其他位置\n"
            "取消(Cancel): 取消操作",
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel
        );
        
        QString targetPath;
        if (choice == QMessageBox::Yes) {
            targetPath = filePath;
        } else if (choice == QMessageBox::No) {
            targetPath = QFileDialog::getSaveFileName(
                this, "另存为", fi.dir().path(), 
                "所有文件 (*)"
            );
            if (targetPath.isEmpty()) return;
        } else {
            return;
        }
        
        // 执行恢复
        const QString appDir = QCoreApplication::applicationDirPath();
        QString program = appDir + "/fsyncpro";
        QStringList args;
        args << "--restore" << selectedBak << "--to" << targetPath << "-g";
        
        QProcess proc;
        proc.setWorkingDirectory(appDir);
        proc.start(program, args);
        if (!proc.waitForFinished(5000)) {
            QMessageBox::warning(this, "错误", "恢复超时");
            return;
        }
        
        if (proc.exitCode() == 0) {
            QMessageBox::information(this, "成功", "文件已恢复到：\n" + targetPath);
        } else {
            QMessageBox::warning(this, "失败", "恢复失败：\n" + 
                QString::fromUtf8(proc.readAllStandardError()));
        }
    });
    
    contextMenu.addSeparator();
    
    // 在文件管理器中显示
    QAction *showInExplorer = contextMenu.addAction(tr("在文件管理器中显示"));
    connect(showInExplorer, &QAction::triggered, [filePath]() {
        QFileInfo fi(filePath);
        if (fi.exists()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(fi.dir().path()));
        }
    });
    
    contextMenu.exec(ui->fileTable->viewport()->mapToGlobal(pos));
}

// ==================== 界面导航函数 ====================

// 双击任务行进入详情视图
void MainWindow::onTaskTableDoubleClicked(const QModelIndex &index) {
    if (index.row() < 0) return;
    QString taskName = ui->taskTable->item(index.row(), 0)->text();
    showTaskDetail(taskName);
}

// 显示任务列表视图
void MainWindow::showTaskList() {
    ui->stackedWidget->setCurrentIndex(0);
    listTasks();
}

// 显示任务详情视图
void MainWindow::showTaskDetail(const QString &taskName) {
    currentTaskName = taskName;
    loadTaskInfo(taskName);
    ui->stackedWidget->setCurrentIndex(1);
}

// 加载任务信息到详情界面
void MainWindow::loadTaskInfo(const QString &taskName) {
    QString file = QString("tasks/%1.json").arg(taskName);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "警告", "无法读取任务配置");
        return;
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    QJsonObject obj = doc.object();
    
    // 更新UI显示
    ui->taskNameLabel->setText(taskName);
    ui->sourceLabel->setText(obj.value("source").toString());
    ui->targetLabel->setText(obj.value("target").toString());
    
    bool twoWay = (obj.value("two_way").toInt(0) != 0);
    ui->modeLabel->setText(twoWay ? "双向同步" : "单向同步");
    
    QString lastSync = obj.value("lastSync").toString();
    ui->lastSyncLabel->setText(lastSync.isEmpty() ? "从未同步" : lastSync);
    
    // 清空结果表格
    ui->fileTable->setRowCount(0);
    ui->conflictTable->setRowCount(0);
    
    // 重置状态
    ui->statusLabel->setText("就绪");
    ui->progressBar->setValue(0);
    ui->tabWidget->setCurrentIndex(0);
}

// 返回按钮
void MainWindow::on_backBtn_clicked() {
    showTaskList();
}

// ============================================
// 冲突解决执行功能
// ============================================

void MainWindow::executeConflictResolution(const QString &taskName) {
    // 收集用户选择的冲突解决策略
    QJsonArray conflictResolutions;
    
    for (int row = 0; row < ui->conflictTable->rowCount(); ++row) {
        QString fileName = ui->conflictTable->item(row, 0)->text();
        QString leftPath = ui->conflictTable->item(row, 1)->text();
        QString rightPath = ui->conflictTable->item(row, 2)->text();
        
        QComboBox *strategyBox = qobject_cast<QComboBox*>(ui->conflictTable->cellWidget(row, 4));
        if (!strategyBox) continue;
        
        QString strategy = strategyBox->currentText();
        
        QJsonObject resolution;
        resolution["file"] = fileName;
        resolution["left"] = leftPath;
        resolution["right"] = rightPath;
        resolution["strategy"] = strategy;
        
        conflictResolutions.append(resolution);
    }
    
    if (conflictResolutions.isEmpty()) {
        QMessageBox::information(this, "提示", "没有需要解决的冲突");
        return;
    }
    
    // 保存冲突解决计划到临时文件
    QString planFile = QString("temp_conflict_plan_%1.json").arg(taskName);
    QFile f(planFile);
    if (!f.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "错误", "无法创建冲突解决计划文件");
        return;
    }
    
    QJsonObject plan;
    plan["task"] = taskName;
    plan["resolutions"] = conflictResolutions;
    
    QJsonDocument doc(plan);
    f.write(doc.toJson());
    f.close();
    
    // 执行冲突解决
    ui->statusLabel->setText("正在解决冲突...");
    ui->logTextEdit->append(QString("\n[冲突解决] 开始处理 %1 个冲突文件").arg(conflictResolutions.size()));
    
    int successCount = 0;
    int failCount = 0;
    
    for (const QJsonValue &val : conflictResolutions) {
        QJsonObject res = val.toObject();
        QString leftPath = res["left"].toString();
        QString rightPath = res["right"].toString();
        QString strategy = res["strategy"].toString();
        
        bool success = false;
        
        if (strategy == "使用左侧") {
            // 复制左侧到右侧
            QFile::remove(rightPath);
            success = QFile::copy(leftPath, rightPath);
            ui->logTextEdit->append(QString("  [%1] %2 → 使用左侧版本")
                                    .arg(success ? "成功" : "失败").arg(res["file"].toString()));
        } else if (strategy == "使用右侧") {
            // 复制右侧到左侧
            QFile::remove(leftPath);
            success = QFile::copy(rightPath, leftPath);
            ui->logTextEdit->append(QString("  [%1] %2 → 使用右侧版本")
                                    .arg(success ? "成功" : "失败").arg(res["file"].toString()));
        } else if (strategy == "使用较新") {
            // 比较修改时间
            QFileInfo leftInfo(leftPath);
            QFileInfo rightInfo(rightPath);
            
            if (leftInfo.lastModified() > rightInfo.lastModified()) {
                QFile::remove(rightPath);
                success = QFile::copy(leftPath, rightPath);
                ui->logTextEdit->append(QString("  [%1] %2 → 使用左侧（较新）")
                                        .arg(success ? "成功" : "失败").arg(res["file"].toString()));
            } else {
                QFile::remove(leftPath);
                success = QFile::copy(rightPath, leftPath);
                ui->logTextEdit->append(QString("  [%1] %2 → 使用右侧（较新）")
                                        .arg(success ? "成功" : "失败").arg(res["file"].toString()));
            }
        }
        
        if (success) successCount++;
        else failCount++;
    }
    
    // 删除临时计划文件
    QFile::remove(planFile);
    
    // 更新状态
    QString resultMsg = QString("冲突解决完成：成功 %1 个，失败 %2 个").arg(successCount).arg(failCount);
    ui->statusLabel->setText(resultMsg);
    ui->logTextEdit->append(QString("\n[冲突解决] %1\n").arg(resultMsg));
    
    // 清空冲突表格
    ui->conflictTable->setRowCount(0);
    
    QMessageBox::information(this, "冲突解决", resultMsg);
}

// 检查并执行定时任务
void MainWindow::checkScheduledTasks() {
    // 如果当前正在执行同步，跳过检查
    if (isSyncing) {
        return;
    }
    
    QDateTime now = QDateTime::currentDateTime();
    QDir tasksDir("tasks");
    QStringList filters;
    filters << "*.json";
    QFileInfoList taskFiles = tasksDir.entryInfoList(filters, QDir::Files);
    
    for (const QFileInfo &fileInfo : taskFiles) {
        QString taskName = fileInfo.completeBaseName();
        QString filePath = fileInfo.absoluteFilePath();
        
        // 读取任务配置
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        
        QByteArray data = file.readAll();
        file.close();
        
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            continue;
        }
        
        QJsonObject obj = doc.object();
        QString schedule = obj.value("schedule").toString("manual");
        
        // 跳过手动任务
        if (schedule == "manual" || schedule.isEmpty()) {
            continue;
        }
        
        // 检查是否需要执行
        bool shouldRun = false;
        
        if (schedule.startsWith("every_")) {
            // 周期性任务：every_5_minutes, every_10_minutes, every_30_minutes, every_1_hour
            int minutes = 0;
            if (schedule == "every_5_minutes") minutes = 5;
            else if (schedule == "every_10_minutes") minutes = 10;
            else if (schedule == "every_30_minutes") minutes = 30;
            else if (schedule == "every_1_hour") minutes = 60;
            
            if (minutes > 0) {
                QDateTime lastRun = lastRunTime.value(taskName, QDateTime());
                if (!lastRun.isValid() || lastRun.secsTo(now) >= minutes * 60) {
                    shouldRun = true;
                }
            }
        } else if (schedule.startsWith("daily_")) {
            // 每天定时：daily_00_00, daily_06_00, daily_12_00, daily_18_00
            QString timeStr = schedule.mid(6);  // 提取时间部分
            timeStr.replace('_', ':');  // "00_00" -> "00:00"
            
            QTime scheduledTime = QTime::fromString(timeStr, "HH:mm");
            if (scheduledTime.isValid()) {
                QDateTime lastRun = lastRunTime.value(taskName, QDateTime());
                QTime currentTime = now.time();
                
                // 判断是否在允许执行的时间窗口内（前后5分钟）
                int diffSecs = scheduledTime.secsTo(currentTime);
                bool inTimeWindow = (diffSecs >= 0 && diffSecs < 300);  // 5分钟窗口
                
                // 确保今天还没有执行过
                bool notRunToday = !lastRun.isValid() || 
                                   lastRun.date() < now.date();
                
                if (inTimeWindow && notRunToday) {
                    shouldRun = true;
                }
            }
        }
        
        if (shouldRun) {
            // 执行同步任务
            QString appDir = QCoreApplication::applicationDirPath();
            QString program = appDir + "/fsyncpro.exe";
            
            QStringList args;
            args << "-R" << taskName << "-g";
            
            // 记录执行时间
            lastRunTime[taskName] = now;
            
            // 输出日志
            QString logMsg = QString("[定时执行] 任务 '%1' (schedule=%2) 于 %3 自动启动")
                .arg(taskName)
                .arg(schedule)
                .arg(now.toString("yyyy-MM-dd HH:mm:ss"));
            
            if (ui->logTextEdit) {
                ui->logTextEdit->append(logMsg);
            }
            
            // 启动同步进程
            isSyncing = true;
            syncProcess->setWorkingDirectory(appDir);
            syncProcess->start(program, args);
            progressTimer->start(1000);
            
            if (ui->statusLabel) {
                ui->statusLabel->setText(QString("定时同步: %1").arg(taskName));
            }
            
            // 只执行一个任务，避免并发
            break;
        }
    }
}