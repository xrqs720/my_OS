#include "mainwindow.h"
#include "fileeditordialog.h"
#include "visualizationwidgets.h"
#include <QApplication>
#include <QAction>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QDockWidget>
#include <QFontDatabase>
#include <QLineEdit>
#include <QLibraryInfo>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTableWidget>
#include <QTest>
#include <QTreeWidget>
#include <QTranslator>

class FrontendSmoke : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/msyh.ttc");
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/msyhbd.ttc");
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");
        auto *translator = new QTranslator(qApp);
        if (translator->load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            qApp->installTranslator(translator);
    }
    void previewAndBackendAreIsolated()
    {
        MainWindow window;
        auto live = Frontend::previewSnapshot(0); live.tick = 77;
        window.setSnapshot(live);
        QVERIFY(window.previewMode()); QCOMPARE(window.displayedSnapshot().tick, quint64(12));
        window.setPreviewMode(false); QCOMPARE(window.displayedSnapshot().tick, quint64(77));
        window.setPreviewMode(true); QCOMPARE(window.displayedSnapshot().tick, quint64(12));
    }
    void requestsWaitForBackendConfirmation()
    {
        MainWindow window; window.setPreviewMode(false);
        auto *start = window.findChild<QPushButton *>("startButton");
        QVERIFY(!start->isEnabled());
        auto state = Frontend::previewSnapshot(0); window.setSnapshot(state);
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        start->click(); QCOMPARE(spy.count(), 1); QCOMPARE(spy.at(0).at(0).toString(), QString("start"));
        QVERIFY(!window.displayedSnapshot().running);
        auto *command = window.findChild<QLineEdit *>("commandInput");
        command->setText("copy C:/bin/sum.e D:/bin/cpy.e");
        window.findChild<QPushButton *>("executeButton")->click();
        QCOMPARE(spy.count(), 2);
        QCOMPARE(spy.at(1).at(1).toMap().value("command").toString(), QString("copy C:/bin/sum.e D:/bin/cpy.e"));
        state.running = true; window.setSnapshot(state);
        QVERIFY(!start->isEnabled()); QVERIFY(window.findChild<QPushButton *>("pauseButton")->isEnabled());
    }
    void previewStopsAtLastFixture()
    {
        MainWindow window;
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        window.findChild<QSpinBox *>("speedSpin")->setValue(100);
        window.findChild<QPushButton *>("startButton")->click();
        QTRY_COMPARE_WITH_TIMEOUT(window.displayedSnapshot().tick, quint64(18), 2000);
        QVERIFY(!window.findChild<QPushButton *>("pauseButton")->isEnabled());
        QVERIFY(!window.findChild<QPushButton *>("stepButton")->isEnabled());
        QCOMPARE(spy.count(), 0);
        window.findChild<QPushButton *>("resetButton")->click();
        QCOMPARE(window.displayedSnapshot().tick, quint64(12));
    }
    void diskKeyboardSelectionIsBounded()
    {
        DiskMapWidget map; map.resize(440, 120); map.setDisk(Frontend::previewSnapshot(0).disks[0]);
        map.show(); QSignalSpy spy(&map, &DiskMapWidget::blockActivated);
        QTest::mouseClick(&map, Qt::LeftButton, {}, QPoint(map.width() - 3, map.height() - 3));
        QCOMPARE(spy.count(), 1); QCOMPARE(spy.first().first().toInt(), 127);
        QTest::keyClick(&map, Qt::Key_Right); QTest::keyClick(&map, Qt::Key_Return);
        QCOMPARE(spy.last().first().toInt(), 127);
    }
    void fileSaveRequiresAcknowledgement()
    {
        FileEditorDialog editor("C:/bin/sum.e", "x=1;\nend.\n", false);
        auto *text = editor.findChild<QPlainTextEdit *>("fileContentEditor");
        auto *save = editor.findChild<QPushButton *>("saveFileButton");
        auto *run = editor.findChild<QPushButton *>("runEditorFileButton");
        QSignalSpy spy(&editor, &FileEditorDialog::saveRequested);
        text->setPlainText("x=2;\nend.\n"); QVERIFY(editor.isDirty()); QVERIFY(!run->isEnabled());
        save->click(); QCOMPARE(spy.count(), 1); QVERIFY(text->isReadOnly()); QVERIFY(!save->isEnabled());
        editor.acknowledgeSave(false, "测试：后端拒绝"); QVERIFY(editor.isDirty()); QVERIFY(save->isEnabled());
        save->click(); editor.acknowledgeSave(true, "测试：保存成功");
        QVERIFY(!editor.isDirty()); QVERIFY(run->isEnabled());
        const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
        if (!output.isEmpty()) { editor.show(); QTest::qWait(40); QVERIFY(editor.grab().save(output + "/file-editor.png")); }
    }
    void readonlyFileCannotBeEdited()
    {
        FileEditorDialog editor("C:/doc/msg", "read only", true);
        auto *text = editor.findChild<QPlainTextEdit *>("fileContentEditor");
        QTest::keyClicks(text, "changed"); QCOMPARE(text->toPlainText(), QString("read only"));
        QVERIFY(!editor.findChild<QPushButton *>("saveFileButton")->isEnabled());
    }
    void resourceInspectorDoesNotChangeSystemState()
    {
        MainWindow window; window.show();
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        window.findChild<QAction *>("showFatCAction")->trigger();
        auto dialogs = window.findChildren<QDialog *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(!dialogs.isEmpty());
        auto *diskTable = dialogs.last()->findChild<QTableWidget *>();
        QVERIFY(diskTable); QCOMPARE(diskTable->rowCount(), 128);
        QCOMPARE(diskTable->item(16, 3)->text(), QString("17"));
        const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
        if (!output.isEmpty()) { QTest::qWait(40); QVERIFY(dialogs.last()->grab().save(output + "/fat-inspector.png")); }
        dialogs.last()->close();
        window.findChild<QAction *>("showPartitionsAction")->trigger();
        bool foundPartitions = false;
        for (auto *dialog : window.findChildren<QDialog *>(QString(), Qt::FindDirectChildrenOnly))
            if (dialog->windowTitle().startsWith("主存分区表")) {
                QCOMPARE(dialog->findChild<QTableWidget *>()->rowCount(), 4); foundPartitions = true; dialog->close();
            }
        QVERIFY(foundPartitions); QCOMPARE(spy.count(), 0);
        QCOMPARE(window.displayedSnapshot().tick, quint64(12));
    }
    void disconnectReleasesPendingSaveWithoutLosingEdits()
    {
        MainWindow window; window.setPreviewMode(false); window.setSnapshot(Frontend::previewSnapshot(0));
        window.showFileContent("C:/bin/sum.e", "x=1;\nend.\n", false);
        auto *editor = window.findChild<FileEditorDialog *>(); QVERIFY(editor);
        auto *text = editor->findChild<QPlainTextEdit *>("fileContentEditor");
        text->setPlainText("x=9;\nend.\n");
        editor->findChild<QPushButton *>("saveFileButton")->click(); QVERIFY(text->isReadOnly());
        window.setSnapshot(Frontend::disconnectedSnapshot());
        QVERIFY(!text->isReadOnly()); QVERIFY(editor->isDirty());
        QCOMPARE(text->toPlainText(), QString("x=9;\nend.\n"));
    }
    void directorySearchPreservesMatchingAncestors()
    {
        MainWindow window;
        window.findChild<QLineEdit *>("fileSearch")->setText("sub.e");
        auto *tree = window.findChild<QTreeWidget *>("directoryTree");
        QCOMPARE(tree->topLevelItemCount(), 2);
        QVERIFY(tree->topLevelItem(0)->isHidden()); QVERIFY(!tree->topLevelItem(1)->isHidden());
        QVERIFY(!tree->topLevelItem(1)->child(0)->isHidden());
        QVERIFY(!tree->topLevelItem(1)->child(0)->child(0)->isHidden());
        window.findChild<QLineEdit *>("fileSearch")->clear();
        QVERIFY(!tree->topLevelItem(0)->isHidden());
    }
    void secondaryToolsStayOutOfMainView()
    {
        MainWindow window; window.show();
        QVERIFY(!window.findChild<QWidget *>("modeBanner"));
        auto *dock = window.findChild<QDockWidget *>("eventDock"); QVERIFY(dock);
        QVERIFY(!dock->isVisible());
        auto *action = window.findChild<QAction *>("showLogAction"); QVERIFY(action);
        action->trigger(); QVERIFY(dock->isVisible());
        action->trigger(); QVERIFY(!dock->isVisible());
        auto *search = window.findChild<QLineEdit *>("fileSearch");
        QVERIFY(!search->isVisible());
        window.findChild<QAction *>("searchFilesAction")->trigger(); QVERIFY(search->isVisible());
        window.findChild<QAction *>("searchFilesAction")->trigger(); QVERIFY(!search->isVisible());
        QCOMPARE(window.displayedSnapshot().tick, quint64(12));
    }
    void resourceDetailsAndScreenshots()
    {
        MainWindow window; window.resize(1360, 900); window.show();
        QCOMPARE(window.findChild<QTableWidget *>("deviceTable")->rowCount(), 8);
        QCOMPARE(window.findChild<QTreeWidget *>("directoryTree")->topLevelItemCount(), 2);
        const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
        if (!output.isEmpty()) {
            QTest::qWait(80);
            QVERIFY(window.grab().save(output + "/dashboard.png"));
            window.resize(1200, 780); QTest::qWait(60);
            QVERIFY(window.grab().save(output + "/compact.png"));
            window.setPreviewMode(false); QTest::qWait(40);
            QVERIFY(window.grab().save(output + "/disconnected.png"));
            window.setPreviewMode(true);
            window.showFileContent("C:/bin/sum.e", "late backend response", false);
            QVERIFY(window.findChildren<FileEditorDialog *>().isEmpty());
        }
    }
};

QTEST_MAIN(FrontendSmoke)
#include "frontend_smoke.moc"
