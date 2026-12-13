#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QHash>
#include <QPointer>
#include "frontendstate.h"

class FileEditorDialog;
class QTimer;
class QLabel;
class QTableWidget;
class QTreeWidgetItem;
class QSpinBox;
class QComboBox;
class QDialog;
class ProgramDialog;
class ResourceDialog;
class QAction;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool previewMode() const { return m_preview; }
    const Frontend::Snapshot &displayedSnapshot() const { return m_snapshot; }

public slots:
    // Call these on the GUI thread. A queued signal works for a worker-thread backend.
    void setSnapshot(const Frontend::Snapshot &snapshot);
    void appendCommandOutput(const QString &text, bool error = false);
    void showFileContent(const QString &path, const QString &content, bool readOnly = false);
    void acknowledgeFileSave(const QString &path, bool success, const QString &message);
    void setPreviewMode(bool enabled);
    void acknowledgeProgramCreation(const QString &path, bool success, const QString &message);
    void acknowledgeConfiguration(bool success, const QString &message);

signals:
    // A request is NOT success. The backend executes it and returns a new snapshot / result.
    void actionRequested(const QString &action, const QVariantMap &parameters);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    Ui::MainWindow *ui;
    Frontend::Snapshot m_snapshot, m_liveSnapshot;
    bool m_preview = true, m_previewPlaying = false, m_showHidden = false, m_compact = false;
    int m_previewFrame = 0, m_historyIndex = 0;
    QTimer *m_previewTimer;
    QLabel *m_statusLabel;
    QDialog *m_settingsDialog;
    QSpinBox *m_speedSpin;
    QComboBox *m_modeCombo;
    QSpinBox *m_prioritySpin;
    QLabel *m_runtimeLabel;
    ResourceDialog *m_resourceDialog;
    QAction *m_compactAction;
    QPointer<ProgramDialog> m_programDialog;
    QPointer<QDialog> m_runDialog;
    QStringList m_commandHistory;
    QString m_historyDraft, m_lastIntermediateKey;
    QVector<Frontend::Event> m_uiEvents;
    QVector<QStringList> m_intermediate;
    QHash<QString, QPointer<FileEditorDialog>> m_editors;
    QHash<QString, QString> m_previewEdits;
    QVector<Frontend::FileEntry> m_previewFiles;

    void configureWidgets();
    void configureMenus();
    void render();
    void renderDirectory();
    void renderEvents();
    void updateControls();
    void advancePreview();
    void start();
    void pause();
    void step();
    void reset();
    void submitCommand();
    void request(const QString &action, const QVariantMap &parameters = {});
    void addUiEvent(const QString &message);
    void openSelectedFile();
    void openVirtualFile(const QString &path);
    void openEditor(const QString &path, const QString &content, bool readOnly);
    void runSelectedFile();
    void showProgramDialog();
    void showRunDialog();
    void showPcbPool();
    void showSystemArea();
    void showInterrupts();
    void applyPreviewFiles();
    void createEntry(bool directory);
    void directoryContextMenu(const QPoint &position);
    void showFileProperties(const Frontend::FileEntry &entry);
    void showProcessDetails(QTableWidget *table, const QVector<Frontend::Process> &processes);
    void showPartitions(int selected = -1);
    void showDisk(int diskIndex, int selected = -1);
    void showOpenFiles();
    void exportEvents();
    void showHelp();
    void showTable(const QString &title, const QStringList &headers,
                   const QVector<QStringList> &rows, int selected = -1);
    QString selectedPath() const;
    QString selectedDirectory() const;
    const Frontend::FileEntry *findFile(const QString &path) const;
};
#endif // MAINWINDOW_H
