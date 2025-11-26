#ifndef TASKEDITORDIALOG_H
#define TASKEDITORDIALOG_H

#include <QDialog>
#include <QJsonObject>

namespace Ui { class TaskEditorDialog; }

class TaskEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit TaskEditorDialog(const QString& taskFilePath, QWidget* parent = nullptr);
    ~TaskEditorDialog();

private slots:
    void onAccepted();

private:
    void loadFromJson(const QJsonObject& obj);
    QJsonObject buildJson() const;

private:
    Ui::TaskEditorDialog* ui;
    QString filePath;
};

#endif // TASKEDITORDIALOG_H
