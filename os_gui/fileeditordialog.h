#ifndef FILEEDITORDIALOG_H
#define FILEEDITORDIALOG_H

#include <QDialog>
class QLabel;
class QPlainTextEdit;
class QPushButton;

class FileEditorDialog : public QDialog
{
    Q_OBJECT
public:
    FileEditorDialog(const QString &path, const QString &content, bool readOnly, QWidget *parent = nullptr);
    QString path() const { return m_path; }
    bool isDirty() const;
    void acknowledgeSave(bool success, const QString &message);
signals:
    void saveRequested(const QString &path, const QString &content);
    void runRequested(const QString &path);
    void fileClosed(const QString &path);
protected:
    void closeEvent(QCloseEvent *) override;
private:
    void updateState();
    void save();
    QString m_path, m_savedContent, m_pendingContent;
    bool m_readOnly = false, m_pending = false;
    QPlainTextEdit *m_editor;
    QLabel *m_info, *m_feedback;
    QPushButton *m_saveButton, *m_revertButton, *m_runButton;
};
#endif
