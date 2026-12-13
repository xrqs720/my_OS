#include "mainwindow.h"
#include "fileeditordialog.h"
#include "visualizationwidgets.h"
#include "frontenddialogs.h"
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

    void programRequestRequiresAcknowledgement()
    {
        MainWindow window;
        window.setPreviewMode(false);
        window.setSnapshot(Frontend::previewSnapshot(0));
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        window.findChild<QPushButton *>("newProgramButton")->click();
        auto *dialog = window.findChild<ProgramDialog *>();
        QVERIFY(dialog);
        dialog->findChild<QLineEdit *>("programPathInput")->setText("C:/bin/new.e");
        dialog->findChild<QSpinBox *>("programPriorityInput")->setValue(73);
        auto *code = dialog->findChild<QPlainTextEdit *>("programCodeEditor");
        const QString source = "x=7;\n!A3;\ngob;\nend.\n";
        code->setPlainText(source);
        dialog->findChild<QPushButton *>("createProgramProcessButton")->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toString(), QString("createProgram"));
        const auto params = spy.first().at(1).toMap();
        QCOMPARE(params.value("content").toString(), source);
        QCOMPARE(params.value("priority").toInt(), 73);
        QVERIFY(params.value("createProcess").toBool());
        QVERIFY(code->isReadOnly());
        QCOMPARE(window.displayedSnapshot().pcbUsed, 3);
        window.acknowledgeProgramCreation("C:/bin/new.e", false, "空间不足");
        QVERIFY(!code->isReadOnly());
        QCOMPARE(code->toPlainText(), source);
        dialog->findChild<QPushButton *>("saveProgramButton")->click();
        QVERIFY(!spy.last().at(1).toMap().value("createProcess").toBool());
        window.acknowledgeProgramCreation("C:/bin/new.e", true, "保存成功");
        const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
        if (!output.isEmpty()) {
            QTest::qWait(40);
            QVERIFY(dialog->grab().save(output + "/new-program.png"));
        }
        dialog->close();
    }
    void previewProgramStaysInPreviewSession()
    {
        MainWindow window;
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        window.findChild<QPushButton *>("newProgramButton")->click();
        auto *dialog = window.findChild<ProgramDialog *>();
        dialog->findChild<QLineEdit *>("programPathInput")->setText("C:/bin/new.e");
        dialog->findChild<QPushButton *>("createProgramProcessButton")->click();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(window.displayedSnapshot().pcbUsed, 3);
        bool found = false;
        for (const auto &file : window.displayedSnapshot().files) {
            found = found || file.path == "C:/bin/new.e";
        }
        QVERIFY(found);
        dialog->close();
        window.setPreviewMode(false);
        QVERIFY(window.displayedSnapshot().files.isEmpty());
        window.setPreviewMode(true);
        found = false;
        for (const auto &file : window.displayedSnapshot().files) {
            found = found || file.path == "C:/bin/new.e";
        }
        QVERIFY(found);
    }
    void processLaunchCarriesPriority()
    {
        MainWindow window;
        window.setPreviewMode(false);
        window.setSnapshot(Frontend::previewSnapshot(0));
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        window.findChild<QPushButton *>("createProcessButton")->click();
        auto *dialog = window.findChild<QDialog *>("createProcessDialog");
        QVERIFY(dialog);
        dialog->findChild<QComboBox *>("runProgramPath")->setCurrentText("C:/bin/io.e");
        dialog->findChild<QSpinBox *>("runPriorityInput")->setValue(23);
        dialog->findChild<QPushButton *>("confirmCreateProcessButton")->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toString(), QString("runFile"));
        QCOMPARE(spy.first().at(1).toMap().value("priority").toInt(), 23);
        QCOMPARE(window.displayedSnapshot().pcbUsed, 3);
    }
    void pendingProgramCannotCrossDataSources()
    {
        MainWindow window;
        window.setPreviewMode(false);
        window.setSnapshot(Frontend::previewSnapshot(0));
        window.findChild<QPushButton *>("newProgramButton")->click();
        auto *dialog = window.findChild<ProgramDialog *>();
        auto *text = dialog->findChild<QPlainTextEdit *>("programCodeEditor");
        text->setPlainText("x=9;\nend.\n");
        dialog->findChild<QPushButton *>("saveProgramButton")->click();
        QVERIFY(text->isReadOnly());
        window.setPreviewMode(true);
        QVERIFY(!window.previewMode());
        window.setSnapshot(Frontend::disconnectedSnapshot());
        QVERIFY(!text->isReadOnly());
        QCOMPARE(text->toPlainText(), QString("x=9;\nend.\n"));
        window.setSnapshot(Frontend::previewSnapshot(0));
        dialog->findChild<QPushButton *>("saveProgramButton")->click();
        window.acknowledgeProgramCreation("C:/new.e", true, "保存成功");
        dialog->close();
    }
    void configurationAndCompactionRespectCapabilities()
    {
        MainWindow window;
        window.setPreviewMode(false);
        auto state = Frontend::previewSnapshot(0);
        window.setSnapshot(state);
        window.findChild<QPushButton *>("resourceSettingsButton")->click();
        auto *dialog = window.findChild<ResourceDialog *>();
        auto *apply = dialog->findChild<QPushButton *>("applyResourcesButton");
        QVERIFY(!apply->isEnabled());
        QVERIFY(!window.findChild<QAction *>("compactMemoryAction")->isEnabled());
        state.canConfigureResources = true;
        state.canCompactMemory = true;
        window.setSnapshot(state);
        QVERIFY(apply->isEnabled());
        QVERIFY(window.findChild<QAction *>("compactMemoryAction")->isEnabled());
        dialog->findChild<QComboBox *>("resourcePresetCombo")->setCurrentIndex(1);
        dialog->findChild<QSpinBox *>("memoryBytesInput")->setValue(4096);
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        apply->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toString(), QString("configureResources"));
        QCOMPARE(spy.first().at(1).toMap().value("memoryBytes").toInt(), 4096);
        QCOMPARE(spy.first().at(1).toMap().value("allocationPolicy").toString(), QString("bestFit"));
        QCOMPARE(window.displayedSnapshot().memoryBytes, 512);
        dialog->findChild<QComboBox *>("resourcePresetCombo")->setCurrentIndex(0);
        QCOMPARE(dialog->findChild<QSpinBox *>("memoryBytesInput")->value(), 512);
        QCOMPARE(dialog->findChild<QSpinBox *>("quantumInput")->value(), 5);
        const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
        if (!output.isEmpty()) {
            QTest::qWait(40);
            QVERIFY(dialog->grab().save(output + "/resource-settings.png"));
        }
        state.running = true;
        window.setSnapshot(state);
        QVERIFY(!apply->isEnabled());
        QVERIFY(!window.findChild<QAction *>("compactMemoryAction")->isEnabled());
        dialog->close();
    }
    void courseInspectorsAndQueueFields()
    {
        MainWindow window;
        QCOMPARE(window.findChild<QTableWidget *>("readyTable")->columnCount(), 4);
        QCOMPARE(window.findChild<QTableWidget *>("readyTable")->item(0, 1)->text(), QString("50"));
        QCOMPARE(window.displayedSnapshot().freePcbIds.size(), 7);
        QSignalSpy spy(&window, &MainWindow::actionRequested);
        for (const QString &name : {"showPcbPoolAction", "showSystemAreaAction", "showInterruptsAction"}) {
            window.findChild<QAction *>(name)->trigger();
            auto dialogs = window.findChildren<QDialog *>(QString(), Qt::FindDirectChildrenOnly);
            auto *dialog = dialogs.last();
            QVERIFY(dialog->findChild<QTableWidget *>());
            const QString output = qEnvironmentVariable("OS_GUI_RENDER_DIR");
            if (!output.isEmpty()) {
                QTest::qWait(30);
                QVERIFY(dialog->grab().save(output + "/" + name + ".png"));
            }
            dialog->close();
        }
        QCOMPARE(spy.count(), 0);
        window.findChild<QPushButton *>("stepButton")->click();
        window.findChild<QPushButton *>("stepButton")->click();
        window.findChild<QAction *>("showOutputFileAction")->trigger();
        auto *editor = window.findChild<FileEditorDialog *>();
        QVERIFY(editor);
        auto *text = editor->findChild<QPlainTextEdit *>("fileContentEditor");
        QVERIFY(text->toPlainText().contains("C:/bin/sum.e"));
        QVERIFY(text->toPlainText().contains("x=8"));
        QVERIFY(text->isReadOnly());
        editor->close();
    }
};

QTEST_MAIN(FrontendSmoke)
#include "frontend_smoke.moc"
