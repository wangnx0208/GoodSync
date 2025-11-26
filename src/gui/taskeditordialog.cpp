#include "taskeditordialog.h"
#include "ui_taskeditordialog.h"

#include <QFile>
#include <QFileInfo>
#include <QTime>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>

TaskEditorDialog::TaskEditorDialog(const QString& taskFilePath, QWidget* parent)
    : QDialog(parent), ui(new Ui::TaskEditorDialog), filePath(taskFilePath) {
    ui->setupUi(this);

    // Enable/disable conflict strategy by twoWay
    connect(ui->twoWayCheck, &QCheckBox::toggled, this, [this](bool on){
        if (ui->conflictCombo) ui->conflictCombo->setEnabled(on);
    });

    // Wire buttons
    connect(ui->btnOk, &QPushButton::clicked, this, &TaskEditorDialog::onAccepted);
    connect(ui->btnCancel, &QPushButton::clicked, this, &TaskEditorDialog::reject);

    // Load JSON from file
    QFile f(filePath);
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray data = f.readAll();
        f.close();
        QJsonParseError err; QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            loadFromJson(doc.object());
        }
    }
}

TaskEditorDialog::~TaskEditorDialog() {
    delete ui;
}

void TaskEditorDialog::onAccepted() {
    // Build JSON and write back
    QJsonObject obj = buildJson();
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "错误", "无法写入任务文件");
        return;
    }
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    f.close();
    accept();
}

void TaskEditorDialog::loadFromJson(const QJsonObject& obj) {
    ui->srcEdit->setText(obj.value("source").toString());
    ui->tgtEdit->setText(obj.value("target").toString());
    const bool twoWay = obj.value("two_way").toInt(0) != 0;
    ui->twoWayCheck->setChecked(twoWay);
    int strat = obj.value("strategy").toInt(0);
    if (strat == 1) ui->conflictCombo->setCurrentText("保留源(left)");
    else if (strat == 2) ui->conflictCombo->setCurrentText("保留目标(right)");
    else ui->conflictCombo->setCurrentText("较新优先(newer)");
    ui->conflictCombo->setEnabled(twoWay);

    ui->versionKeepSpin->setValue(obj.value("versionKeepDays").toInt(0));
    
    // 加载定时设置
    QString schedule = obj.value("schedule").toString("manual");
    if (schedule == "manual" || schedule.isEmpty()) {
        ui->scheduleCombo->setCurrentIndex(0);
    } else if (schedule == "every_5_minutes") {
        ui->scheduleCombo->setCurrentIndex(1);
    } else if (schedule == "every_10_minutes") {
        ui->scheduleCombo->setCurrentIndex(2);
    } else if (schedule == "every_30_minutes") {
        ui->scheduleCombo->setCurrentIndex(3);
    } else if (schedule == "every_1_hour") {
        ui->scheduleCombo->setCurrentIndex(4);
    } else if (schedule == "daily_00_00") {
        ui->scheduleCombo->setCurrentIndex(5);
    } else if (schedule == "daily_06_00") {
        ui->scheduleCombo->setCurrentIndex(6);
    } else if (schedule == "daily_12_00") {
        ui->scheduleCombo->setCurrentIndex(7);
    } else if (schedule == "daily_18_00") {
        ui->scheduleCombo->setCurrentIndex(8);
    } else {
        ui->scheduleCombo->setCurrentIndex(0); // 默认手动
    }
}

QJsonObject TaskEditorDialog::buildJson() const {
    QString strategy = "newer";
    const QString text = ui->conflictCombo->currentText();
    if (text.contains("left")) strategy = "left";
    else if (text.contains("right")) strategy = "right";

    QJsonObject obj;
    // Keep original name inferred from file path
    const QString baseName = QFileInfo(filePath).completeBaseName();
    obj["taskName"] = baseName;
    obj["source"] = ui->srcEdit->text();
    obj["target"] = ui->tgtEdit->text();
    obj["two_way"] = ui->twoWayCheck->isChecked() ? 1 : 0;
    obj["strategy"] = strategy == "left" ? 1 : (strategy == "right" ? 2 : 0);
    obj["filters"] = "";
    obj["ignore_hidden"] = 0;
    
    // 转换定时设置
    QString schedule = "manual";
    int scheduleIdx = ui->scheduleCombo->currentIndex();
    switch (scheduleIdx) {
        case 1: schedule = "every_5_minutes"; break;
        case 2: schedule = "every_10_minutes"; break;
        case 3: schedule = "every_30_minutes"; break;
        case 4: schedule = "every_1_hour"; break;
        case 5: schedule = "daily_00_00"; break;
        case 6: schedule = "daily_06_00"; break;
        case 7: schedule = "daily_12_00"; break;
        case 8: schedule = "daily_18_00"; break;
        default: schedule = "manual"; break;
    }
    obj["schedule"] = schedule;
    obj["versionKeepDays"] = ui->versionKeepSpin->value();

    return obj;
}
