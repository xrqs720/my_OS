#pragma once

#include "frontendstate.h"
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

// 新程序的编辑与提交入口；是否保存、是否创建进程由接收方确认。
class ProgramDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ProgramDialog(const QString &directory, int priority, QWidget *parent = nullptr);
    QString submittedPath() const;
    void acknowledge(bool success, const QString &message);
signals:
    void submitRequested(const QString &path, const QString &content, int priority, bool createProcess);
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void submit(bool createProcess);
    QLineEdit *m_path;
    QPlainTextEdit *m_code;
    QSpinBox *m_priority;
    QLabel *m_feedback;
    QPushButton *m_save;
    QPushButton *m_create;
    QComboBox *m_examples;
    QString m_submittedPath;
    QString m_savedContent;
    bool m_pending = false;
};

// 课程基线默认不变；扩展资源只提交配置请求，不在前端伪造硬件。
class ResourceDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ResourceDialog(QWidget *parent = nullptr);
    void setState(const Frontend::Snapshot &state, bool preview);
    void showResult(const QString &message);
signals:
    void configurationRequested(const QVariantMap &parameters);
private:
    void selectPreset(int index);
    QComboBox *m_preset;
    QSpinBox *m_memory;
    QSpinBox *m_pcbs;
    QSpinBox *m_quantum;
    QSpinBox *m_a;
    QSpinBox *m_b;
    QSpinBox *m_c;
    QSpinBox *m_controllers;
    QCheckBox *m_compact;
    QPushButton *m_apply;
    QLabel *m_feedback;
};
