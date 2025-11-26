#include "settingsdialog.h"
#include "ui_settingsdialog.h"

#include <QSettings>
#include <QPushButton>

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent), ui(new Ui::SettingsDialog) {
    ui->setupUi(this);
    loadSettings();
    connect(ui->btnOk, &QPushButton::clicked, this, &SettingsDialog::onAccepted);
    connect(ui->btnCancel, &QPushButton::clicked, this, &SettingsDialog::reject);
}

SettingsDialog::~SettingsDialog() { delete ui; }

void SettingsDialog::loadSettings() {
    QSettings s("GoodSync", "GoodSyncApp");
    ui->defaultSrcEdit->setText(s.value("defaults/src", "").toString());
    ui->defaultTgtEdit->setText(s.value("defaults/tgt", "").toString());
    ui->logKeepDaysSpin->setValue(s.value("log/keep_days", 30).toInt());
    ui->concurrencySpin->setValue(s.value("runtime/concurrency", 4).toInt());
}

void SettingsDialog::saveSettings() {
    QSettings s("GoodSync", "GoodSyncApp");
    s.setValue("defaults/src", ui->defaultSrcEdit->text());
    s.setValue("defaults/tgt", ui->defaultTgtEdit->text());
    s.setValue("log/keep_days", ui->logKeepDaysSpin->value());
    s.setValue("runtime/concurrency", ui->concurrencySpin->value());
    s.sync(); // 立即写入磁盘
}

void SettingsDialog::onAccepted() {
    saveSettings();
    accept();
}
