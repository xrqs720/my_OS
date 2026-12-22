#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "fileeditordialog.h"
#include "frontenddialogs.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCompleter>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScreen>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
#include <QTableWidget>
#include <QTextCursor>
#include <QTimer>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <utility>

namespace {
// 空字符串统一显示为破折号，表示暂时没有对应数据。
QString shown(const QString &text)
{
    if (text.isEmpty()) {
        return QStringLiteral("—");
    }
    return text;
}

// 更新表格内容，尽量保留原来的选中行和滚动位置。
void fillTable(QTableWidget *table, const QVector<QStringList> &rows)
{
    const int selected = table->currentRow();
    const int scroll = table->verticalScrollBar()->value();
    table->setUpdatesEnabled(false);
    table->setRowCount(int(rows.size()));
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < table->columnCount(); ++c) {
            auto *item = new QTableWidgetItem(rows[r].value(c));
            item->setToolTip(rows[r].value(c));
            if (c == 0) {
                item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            }
            table->setItem(r, c, item);
        }
    }
    if (selected >= 0 && selected < rows.size()) {
        table->selectRow(selected);
    }
    table->verticalScrollBar()->setValue(scroll);
    table->setUpdatesEnabled(true);
}

// 把一段文字转换成 CSV 文件中可安全保存的单元格文本。
QString csvCell(QString text)
{
    // 避免导出的日志内容被 Excel 当成公式执行。
    if (!text.isEmpty() && QString("=+-@").contains(text.front())) {
        text.prepend('\'');
    }
    text.replace('"', "\"\"");
    return '"' + text + '"';
}

// 界面样式：这里只设置颜色、字体和留白，不处理模拟系统逻辑。
const QString Style = R"(
QMainWindow, #centralwidget { background: #f1f4f8; }
QDialog { background: #f4f7fa; }
QWidget { color: #273d50; font-family: "Microsoft YaHei UI", "Microsoft YaHei", sans-serif; font-size: 12px; }
/* 下拉菜单使用明确的浅色样式，保证深色系统主题下文字也清晰。 */
QMenuBar::item:selected, QMenuBar::item:pressed { background: white; color: black; }
QMenu { background-color: white; color: black; border: 1px solid #d4dfe9; }
QMenu::item { background-color: white; color: black; padding: 5px 24px 5px 20px; }
QMenu::item:selected { background-color: #e3eef7; color: black; }
QMenu::item:disabled { color: #777777; }
QMenu::separator { height: 1px; background: #dce4ec; margin: 4px 8px; }
QLabel { background: transparent; }
QLabel#appTitle { color: #153d5b; font-size: 20px; font-weight: 600; }
QLabel#modeBadge { color: #7a8c9d; padding: 3px 6px; }
#clockCard, #processCard, #quantumCard { background: white; border: 1px solid #dce4ec; border-radius: 5px; }
#clockCaption, #processCaption, #quantumCaption { color: #718597; font-size: 11px; }
#clockValue, #processValue, #quantumValue { color: #183e5b; font-size: 20px; font-weight: 600; }
QGroupBox { background: white; border: 1px solid #d7e1eb; border-radius: 6px; margin-top: 13px; padding-top: 8px; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; left: 11px; padding: 0 5px; color: #345772; }
QScrollArea, #systemContents, #resultsContents, #filesContents { background: transparent; border: none; }
QSplitter::handle { background: transparent; width: 9px; }
QSplitter::handle:hover { background: #d8e4ef; }
QPushButton, QToolButton { background: #f5f8fb; color: #365974; border: 1px solid #d4e0ea; border-radius: 4px; padding: 5px 11px; min-height: 19px; }
QPushButton:hover, QToolButton:hover { background: #e7f0f7; border-color: #9cbdd6; }
QPushButton:pressed { background: #d7e7f3; }
QPushButton:disabled { color: #a3afba; background: #f3f5f7; border-color: #e1e6eb; }
QPushButton#startButton, QPushButton#executeButton { color: white; background: #236eaa; border-color: #236eaa; }
QPushButton#startButton:hover, QPushButton#executeButton:hover { background: #195b90; }
QPushButton#startButton:disabled, QPushButton#executeButton:disabled { background: #b5c5d3; border-color: #b5c5d3; color: #f6f8fa; }
QLineEdit, QComboBox, QSpinBox { background: white; border: 1px solid #d4dfe9; border-radius: 4px; padding: 5px 7px; min-height: 19px; selection-background-color: #bad7ed; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color: #4b8cbb; }
QComboBox { padding-right: 22px; }
QTableWidget, QTreeWidget, QPlainTextEdit { border: 1px solid #e0e7ef; border-radius: 4px; background: white; alternate-background-color: #f5f8fb; selection-background-color: #dfedf8; selection-color: #1b5079; outline: none; }
QTableWidget::item, QTreeWidget::item { padding: 3px 4px; }
QHeaderView::section { background: #edf3f8; color: #6c8194; border: none; border-bottom: 1px solid #dce5ed; padding: 5px 3px; font-weight: normal; }
QPlainTextEdit#commandOutput { background: #173247; color: #dbeaf4; border-color: #173247; padding: 5px; font-family: Consolas, monospace; }
QLabel#instructionValue { color: #246fa5; font-size: 25px; font-family: Consolas, monospace; padding: 1px 0; }
QLabel#xValue { color: #246fa5; font-size: 32px; font-weight: 600; }
QLabel#pcRegCaption, QLabel#drRegCaption, QLabel#xRegCaption, QLabel#pswRegCaption, QLabel#instructionCaption { color: #8190a0; font-size: 10px; }
QLabel#pcValue, QLabel#drValue, QLabel#pswValue { color: #294e6d; font-weight: 600; }
QLabel#cpuStateLabel { color: #23816b; }
QLabel#memorySummary, QLabel#memoryLegend, QLabel#diskLegend, QLabel#diskCSummary, QLabel#diskDSummary { font-size: 10px; color: #71869a; }
QStatusBar { background: #e8eef4; color: #72869b; }
QScrollBar:vertical { background: #edf2f6; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: #c4d2df; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QToolTip { background: #183e58; color: white; border: none; padding: 6px; }
QMainWindow[compact="true"] QWidget { font-size: 11px; }
QMainWindow[compact="true"] QLabel#appTitle { font-size: 20px; }
QMainWindow[compact="true"] QLabel#clockValue, QMainWindow[compact="true"] QLabel#processValue,
QMainWindow[compact="true"] QLabel#quantumValue { font-size: 18px; }
QMainWindow[compact="true"] QPushButton { padding: 3px 8px; min-height: 16px; }
QMainWindow[compact="true"] QLineEdit, QMainWindow[compact="true"] QComboBox,
QMainWindow[compact="true"] QSpinBox { padding: 3px 6px; min-height: 16px; }
QMainWindow[compact="true"] QGroupBox { margin-top: 10px; padding-top: 5px; }
QMainWindow[compact="true"] QHeaderView::section { padding: 3px 2px; }
QMainWindow[compact="true"] QLabel#instructionValue { font-size: 20px; }
QMainWindow[compact="true"] QLabel#xValue { font-size: 26px; }
)";
} // namespace

// 创建主窗口：加载界面，连接交互，先显示第一份样例数据。
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    qRegisterMetaType<Frontend::Snapshot>();
    setStyleSheet(Style);
    setWindowIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
    m_previewTimer = new QTimer(this);
    m_statusLabel = new QLabel(this);
    ui->statusbar->addWidget(m_statusLabel, 1);
    configureWidgets();
    configureMenus();
    m_liveSnapshot = Frontend::disconnectedSnapshot();
    m_snapshot = Frontend::previewSnapshot(0);
    render();
    if (auto *screen = QGuiApplication::primaryScreen()) {
        const QSize available = screen->availableGeometry().size() - QSize(36, 60);
        resize(qMin(1360, available.width()), qMin(900, available.height()));
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

// 设置控件外观，并连接“用户操作”和“处理函数”。
void MainWindow::configureWidgets()
{
    ui->mainSplitter->setSizes({490, 220, 520});
    ui->commandGroup->setMaximumHeight(180);
    // 事件面板默认收起，需要时从菜单打开。
    ui->eventDock->hide();
    ui->eventTable->setMinimumHeight(115);

    // 创建运行设置窗口：时钟间隔与数据来源。
    m_settingsDialog = new QDialog(this);
    m_settingsDialog->setWindowTitle("运行设置");
    auto *settings = new QFormLayout(m_settingsDialog);
    m_speedSpin = new QSpinBox(m_settingsDialog);
    m_speedSpin->setObjectName("speedSpin");
    m_speedSpin->setRange(100, 3000);
    m_speedSpin->setSingleStep(100);
    m_speedSpin->setValue(900);
    m_speedSpin->setSuffix(" ms");
    m_modeCombo = new QComboBox(m_settingsDialog);
    m_modeCombo->setObjectName("modeCombo");
    m_modeCombo->addItems({"样例预览", "后端数据"});
    settings->addRow("时钟间隔", m_speedSpin);
    settings->addRow("数据来源", m_modeCombo);
    auto *closeSettings = new QDialogButtonBox(QDialogButtonBox::Close, m_settingsDialog);
    settings->addRow(closeSettings);
    connect(closeSettings, &QDialogButtonBox::rejected, m_settingsDialog, &QDialog::hide);
    auto *resources = new QPushButton("资源配置…", m_settingsDialog);
    resources->setObjectName("resourceSettingsButton");
    settings->addRow(resources);
    m_resourceDialog = new ResourceDialog(this);
    connect(resources, &QPushButton::clicked, this, [this] {
        m_resourceDialog->setState(m_snapshot, m_preview);
        m_resourceDialog->show();
        m_resourceDialog->raise();
    });
    connect(m_resourceDialog, &ResourceDialog::configurationRequested, this,
            [this](const QVariantMap &parameters) { request("configureResources", parameters); });

    // 优先级是进程属性，默认课程调度仍然使用时间片轮转。
    m_prioritySpin = new QSpinBox(this);
    m_prioritySpin->setObjectName("defaultPriorityInput");
    m_prioritySpin->setRange(0, 99);
    m_prioritySpin->setValue(50);
    m_prioritySpin->setPrefix("优先级 ");
    m_prioritySpin->setToolTip("用于后续命令或程序创建的优先级，不改变时间片轮转算法。");
    ui->commandLineLayout->insertWidget(0, m_prioritySpin);
    ui->commandLineLayout->setStretch(0, 0);
    ui->commandLineLayout->setStretch(1, 0);
    ui->commandLineLayout->setStretch(2, 1);
    ui->commandLineLayout->setStretch(3, 0);
    m_runtimeLabel = new QLabel(this);
    m_runtimeLabel->setObjectName("executionTicksLabel");
    ui->processCardLayout->addWidget(m_runtimeLabel);

    // 先统一表格显示规则，再调整各个表格的列宽。
    for (auto *table : findChildren<QTableWidget *>()) {
        table->verticalHeader()->hide();
        table->setSortingEnabled(false);
        table->horizontalHeader()->setHighlightSections(false);
        table->horizontalHeader()->setStretchLastSection(false);
        table->horizontalHeader()->setSectionResizeMode(table->columnCount() - 1,
                                                        QHeaderView::Stretch);
        table->horizontalHeader()->setMinimumSectionSize(32);
        table->horizontalHeader()->setDefaultSectionSize(64);
        table->verticalHeader()->setDefaultSectionSize(25);
        table->setWordWrap(false);
        table->setTextElideMode(Qt::ElideRight);
    }
    for (auto *table : {ui->readyTable, ui->blockedTable}) {
        table->setColumnWidth(0, 94);
        table->setColumnWidth(1, 38);
        table->setColumnWidth(2, 38);
    }
    ui->readyTable->setColumnWidth(3, 34);
    ui->readyTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->readyTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    ui->blockedTable->horizontalHeader()->setMinimumSectionSize(28);
    for (int col = 0; col < 4; ++col) {
        ui->deviceTable->setColumnWidth(col, QVector<int>{65, 67, 76, 38}.at(col));
    }
    ui->deviceTable->verticalHeader()->setDefaultSectionSize(22);
    ui->completedTable->setColumnWidth(0, 64);
    ui->completedTable->setColumnWidth(1, 45);
    ui->eventTable->setColumnWidth(0, 42);
    ui->eventTable->setColumnWidth(1, 46);
    ui->eventTable->verticalHeader()->setDefaultSectionSize(32);
    ui->directoryTree->setColumnWidth(0, 230);
    ui->directoryTree->setColumnWidth(1, 65);
    ui->directoryTree->header()->setStretchLastSection(true);
    ui->commandOutput->setMaximumBlockCount(1500);
    ui->currentDirectoryLabel->setMaximumWidth(95);

    // 命令框支持历史记录和预设命令补全。
    ui->commandInput->installEventFilter(this);
    auto *completer = new QCompleter(QStringList{"create ",
                                                 "copy ",
                                                 "delete ",
                                                 "move ",
                                                 "type ",
                                                 "edit ",
                                                 "change ",
                                                 "format ",
                                                 "makdir ",
                                                 "chadir ",
                                                 "rdir ",
                                                 "deldir ",
                                                 "help",
                                                 "clear"},
                                     this);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    ui->commandInput->setCompleter(completer);
    m_speedSpin->setToolTip("每次状态推进之间的间隔，系统时钟的单位仍是 tick。");

    // connect 把“点击按钮”等信号与处理函数连接起来。
    connect(ui->startButton, &QPushButton::clicked, this, &MainWindow::start);
    connect(ui->pauseButton, &QPushButton::clicked, this, &MainWindow::pause);
    connect(ui->stepButton, &QPushButton::clicked, this, &MainWindow::step);
    connect(ui->resetButton, &QPushButton::clicked, this, &MainWindow::reset);
    connect(ui->newProgramButton, &QPushButton::clicked, this, &MainWindow::showProgramDialog);
    connect(ui->createProcessButton, &QPushButton::clicked, this, &MainWindow::showRunDialog);
    ui->eventFilterCombo->addItem("中断");
    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, [this](int i) {
        setPreviewMode(i == 0);
    });
    connect(m_speedSpin, &QSpinBox::valueChanged, this, [this](int value) {
        m_previewTimer->setInterval(value);
        if (!m_preview) {
            request("setTickInterval", {{"milliseconds", value}});
        }
    });
    connect(m_previewTimer, &QTimer::timeout, this, &MainWindow::advancePreview);
    connect(ui->executeButton, &QPushButton::clicked, this, &MainWindow::submitCommand);
    connect(ui->commandInput, &QLineEdit::returnPressed, this, &MainWindow::submitCommand);
    connect(ui->memoryMap, &MemoryMapWidget::regionActivated, this, &MainWindow::showPartitions);
    connect(ui->diskCMap, &DiskMapWidget::blockActivated, this, [this](int i) {
        showDisk(0, i);
    });
    connect(ui->diskDMap, &DiskMapWidget::blockActivated, this, [this](int i) {
        showDisk(1, i);
    });
    connect(ui->eventFilterCombo, &QComboBox::currentTextChanged, this, &MainWindow::renderEvents);
    connect(ui->eventSearch, &QLineEdit::textChanged, this, &MainWindow::renderEvents);
    connect(ui->fileSearch, &QLineEdit::textChanged, this, &MainWindow::renderDirectory);
    connect(ui->exportLogButton, &QPushButton::clicked, this, &MainWindow::exportEvents);
    connect(ui->directoryTree,
            &QTreeWidget::itemDoubleClicked,
            this,
            [this](QTreeWidgetItem *item, int) {
                const auto *file = findFile(item->data(0, Qt::UserRole).toString());
                if (file && !file->directory) {
                    openVirtualFile(file->path);
                }
            });
    connect(ui->directoryTree,
            &QTreeWidget::customContextMenuRequested,
            this,
            &MainWindow::directoryContextMenu);
    connect(
        ui->directoryTree, &QTreeWidget::itemSelectionChanged, this, &MainWindow::updateControls);
    connect(ui->readyTable, &QTableWidget::cellDoubleClicked, this, [this] {
        showProcessDetails(ui->readyTable, m_snapshot.ready);
    });
    connect(ui->blockedTable, &QTableWidget::cellDoubleClicked, this, [this] {
        showProcessDetails(ui->blockedTable, m_snapshot.blocked);
    });
    connect(ui->eventTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (auto *item = ui->eventTable->item(row, 2)) {
            QMessageBox::information(this, "事件详情", item->text());
        }
    });
    connect(ui->completedTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0 || row >= m_snapshot.results.size()) {
            return;
        }
        const auto &r = m_snapshot.results[row];
        QMessageBox::information(
            this,
            "进程执行结果",
            QString("进程：%1\n源文件：%2\n完成时钟：%3 tick\n最终结果：x = %4")
                .arg(r.process, r.sourcePath)
                .arg(r.tick)
                .arg(r.value));
    });

    // 快捷键与按钮共用同一套操作函数。
    connect(new QShortcut(QKeySequence("F5"), this), &QShortcut::activated, this, [this] {
        bool running = m_snapshot.running;
        if (m_preview) {
            running = m_previewPlaying;
        }
        if (running) {
            pause();
        } else {
            start();
        }
    });
    connect(
        new QShortcut(QKeySequence("F10"), this), &QShortcut::activated, this, &MainWindow::step);
    connect(new QShortcut(QKeySequence("Ctrl+L"), this), &QShortcut::activated, this, [this] {
        ui->commandInput->setFocus();
    });
}

// 创建菜单，让菜单项调用对应的操作函数。
void MainWindow::configureMenus()
{
    auto *file = ui->menubar->addMenu("文件");
    file->addAction("新建程序…", this, &MainWindow::showProgramDialog);
    file->addAction("新建模拟文件…", this, [this] {
        createEntry(false);
    });
    file->addAction("新建目录…", this, [this] {
        createEntry(true);
    });
    file->addAction("查看 / 编辑选中文件", this, &MainWindow::openSelectedFile);
    file->addSeparator();
    file->addAction("导出事件记录…", this, &MainWindow::exportEvents);
    file->addSeparator();
    file->addAction("退出", this, &QWidget::close);
    auto *view = ui->menubar->addMenu("查看");
    view->addAction("主存分区表",
                    this,
                    [this] {
                        showPartitions();
                    })
        ->setObjectName("showPartitionsAction");
    view->addAction("打开文件表", this, &MainWindow::showOpenFiles);
    view->addAction("PCB 池与空白链", this, &MainWindow::showPcbPool)->setObjectName("showPcbPoolAction");
    view->addAction("系统区分配", this, &MainWindow::showSystemArea)->setObjectName("showSystemAreaAction");
    view->addAction("中断与时钟", this, &MainWindow::showInterrupts)->setObjectName("showInterruptsAction");
    view->addAction("程序输出文件 out", this, [this] {
        if (findFile(m_snapshot.outputPath)) {
            openVirtualFile(m_snapshot.outputPath);
        } else {
            appendCommandOutput("当前状态尚未提供 out 文件；进程结束后应由后端写入结果。");
        }
    })->setObjectName("showOutputFileAction");
    view->addAction("C 盘 FAT",
                    this,
                    [this] {
                        showDisk(0);
                    })
        ->setObjectName("showFatCAction");
    view->addAction("D 盘 FAT", this, [this] {
        showDisk(1);
    });
    view->addAction("执行轨迹", this, [this] {
        showTable("执行轨迹", {"时钟", "IR", "x"}, m_intermediate);
    });
    auto *log = ui->eventDock->toggleViewAction();
    log->setText("系统日志");
    log->setObjectName("showLogAction");
    log->setShortcut(QKeySequence("Ctrl+J"));
    view->addAction(log);
    auto *search = view->addAction("搜索文件");
    search->setObjectName("searchFilesAction");
    search->setCheckable(true);
    search->setShortcut(QKeySequence::Find);
    connect(search, &QAction::toggled, this, [this](bool on) {
        ui->fileSearch->setVisible(on);
        if (on) {
            ui->fileSearch->setFocus();
        } else {
            ui->fileSearch->clear();
        }
    });
    view->addSeparator();
    auto *hidden = view->addAction("显示隐藏文件");
    hidden->setCheckable(true);
    connect(hidden, &QAction::toggled, this, [this](bool on) {
        m_showHidden = on;
        renderDirectory();
    });
    view->addAction("恢复三栏比例", this, [this] {
        ui->mainSplitter->setSizes({490, 220, 520});
    });
    auto *run = ui->menubar->addMenu("运行");
    run->addAction("创建进程…", this, &MainWindow::showRunDialog);
    run->addAction("设置…", this, [this] {
        m_settingsDialog->show();
        m_settingsDialog->raise();
    });
    run->addAction("刷新状态", this, [this] {
        if (m_preview) {
            render();
        } else {
            request("refresh");
        }
    });
    m_compactAction = run->addAction("整理用户内存（拼接）…", this, [this] {
        if (QMessageBox::question(this, "内存拼接", "请求后端移动已分配分区并更新进程地址？",
                                  QMessageBox::Yes | QMessageBox::Cancel,
                                  QMessageBox::Cancel) == QMessageBox::Yes) {
            request("compactMemory");
        }
    });
    m_compactAction->setObjectName("compactMemoryAction");
    m_compactAction->setToolTip("后端暂停且支持拼接时可用；前端不搬动内存数据。");
    auto *disk = ui->menubar->addMenu("模拟磁盘");
    for (const QString &letter : {"C", "D"}) {
        disk->addAction("格式化 " + letter + " 盘…", this, [this, letter] {
            if (m_preview) {
                request("formatDisk", {{"disk", letter}});
                return;
            }
            if (!m_snapshot.connected) {
                addUiEvent("后端尚未连接，无法格式化模拟磁盘。");
                return;
            }
            if (QMessageBox::warning(this,
                                     "格式化模拟磁盘",
                                     "将请求清空模拟 " + letter + " 盘的文件。是否继续？",
                                     QMessageBox::Yes | QMessageBox::Cancel,
                                     QMessageBox::Cancel) == QMessageBox::Yes) {
                request("formatDisk", {{"disk", letter}});
            }
        });
    }
    auto *help = ui->menubar->addMenu("帮助");
    help->addAction("操作说明与命令语法", this, &MainWindow::showHelp);
    help->addAction("关于", this, [this] {
        QMessageBox::about(
            this,
            "关于操作系统模拟器",
            "<h3>操作系统模拟器</h3><p>单用户、多道程序设计的教学可视化界面。</p>"
            "<p>时钟、内存、磁盘和进程均属于模拟系统。</"
            "p><p>样例预览展示固定状态；切换后端数据后，由实际模拟模块提供状态。</p>");
    });
}

// 接收后端提供的整份状态数据；后端模式下立即刷新显示。
void MainWindow::setSnapshot(const Frontend::Snapshot &snapshot)
{
    // 即使正在预览样例，也先保存最新的后端状态，供切换时使用。
    m_liveSnapshot = snapshot;
    if (!snapshot.connected && !m_preview) {
        if (m_programDialog) {
            m_programDialog->acknowledge(false, "后端已断开，保存或创建尚未确认。");
        }
        for (const auto &editor : std::as_const(m_editors)) {
            if (editor) {
                editor->acknowledgeSave(false, "后端连接已断开，修改尚未确认保存。");
            }
        }
    }
    if (!m_preview) {
        m_snapshot = snapshot;
        if (m_resourceDialog->isVisible()) {
            m_resourceDialog->setState(snapshot, false);
        }
        render();
    }
}

// 在固定样例与后端数据之间切换，清理上一种模式的临时显示。
void MainWindow::setPreviewMode(bool enabled)
{
    // 数据来源没有变化时，不必重复关闭窗口和刷新界面。
    if (m_preview == enabled) {
        return;
    }

    // 新建窗口也属于当前数据源，不能跨样例和后端继续提交。
    if (m_programDialog && !m_programDialog->close()) {
        QSignalBlocker block(m_modeCombo);
        m_modeCombo->setCurrentIndex(m_preview ? 0 : 1);
        return;
    }
    if (m_runDialog) {
        m_runDialog->close();
    }

    // 先关闭已打开的编辑器；用户取消关闭时，保留原来的数据来源。
    for (const auto &editor : std::as_const(m_editors)) {
        if (editor && !editor->close()) {
            QSignalBlocker block(m_modeCombo);
            if (m_preview) {
                m_modeCombo->setCurrentIndex(0);
            } else {
                m_modeCombo->setCurrentIndex(1);
            }
            return;
        }
    }

    m_editors.clear();
    // 切换到样例前，先暂停真实后端的定时推进。
    if (enabled && m_snapshot.connected && m_snapshot.running) {
        request("pause");
    }
    m_previewTimer->stop();
    m_previewPlaying = false;
    m_preview = enabled;
    m_intermediate.clear();
    m_lastIntermediateKey.clear();
    m_uiEvents.clear();

    // 只更新下拉框显示，不再次触发它的数据来源切换信号。
    {
        QSignalBlocker block(m_modeCombo);
        if (enabled) {
            m_modeCombo->setCurrentIndex(0);
        } else {
            m_modeCombo->setCurrentIndex(1);
        }
    }

    // 样例数据和真实后端数据分别保存，切换时选用对应的状态。
    if (enabled) {
        m_snapshot = Frontend::previewSnapshot(m_previewFrame);
    } else {
        m_snapshot = m_liveSnapshot;
    }

    ui->commandOutput->clear();
    if (enabled) {
        appendCommandOutput("已切换至样例。");
    } else {
        appendCommandOutput("已切换至后端数据。");
    }
    if (m_resourceDialog->isVisible()) {
        m_resourceDialog->setState(m_snapshot, m_preview);
    }
    render();
}

// 把当前状态 m_snapshot 显示到各个控件中。
void MainWindow::render()
{
    applyPreviewFiles();
    const bool connected = m_snapshot.connected;

    // 统计已分配给进程的内存；owner 为空的区域表示空闲区。
    int memoryUsed = 0;
    for (const auto &region : m_snapshot.memory) {
        if (!region.owner.isEmpty()) {
            memoryUsed += qMax(0, region.length);
        }
    }

    // 顶部显示时钟、当前进程和时间片。未连接时不展示虚假的运行状态。
    if (connected) {
        ui->clockValue->setText(QString::number(m_snapshot.tick) + " tick");
    } else {
        ui->clockValue->setText("—");
    }

    if (!connected) {
        ui->processValue->setText("等待后端");
    } else if (m_snapshot.current.id.isEmpty()) {
        ui->processValue->setText("idle · 空闲");
    } else {
        ui->processValue->setText(m_snapshot.current.id + " · " + m_snapshot.current.name);
    }
    ui->processValue->setToolTip(m_snapshot.current.sourcePath);
    if (connected) {
        m_runtimeLabel->setText(QString("执行 %1 tick · 优先级 %2")
            .arg(m_snapshot.current.executedTicks).arg(m_snapshot.current.priority));
    } else {
        m_runtimeLabel->setText("执行时间与优先级等待后端提供");
    }

    if (connected) {
        const QString quantumText =
            QString("%1 / %2").arg(m_snapshot.quantumRemaining).arg(m_snapshot.quantum);
        ui->quantumValue->setText(quantumText);
    } else {
        ui->quantumValue->setText("—");
    }

    if (m_preview) {
        ui->modeBadge->setText("样例");
        ui->modeBadge->setToolTip("固定样例数据；在“运行 → 设置”中切换数据来源。");
    } else if (connected) {
        ui->modeBadge->setText("后端");
        ui->modeBadge->setToolTip("显示模拟内核返回的状态。");
    } else {
        ui->modeBadge->setText("未接入");
        ui->modeBadge->setToolTip("等待模拟内核接入。");
    }

    // CPU 区域只读取状态数据；取指、执行和调度都由后端完成。
    ui->instructionValue->setText(shown(m_snapshot.instruction));

    if (connected && !m_snapshot.current.id.isEmpty()) {
        ui->pcValue->setText(QString::number(m_snapshot.current.pc));
    } else {
        ui->pcValue->setText("—");
    }

    if (connected) {
        ui->drValue->setText(QString::number(m_snapshot.dr));
    } else {
        ui->drValue->setText("—");
    }

    if (connected && !m_snapshot.current.id.isEmpty()) {
        ui->xValue->setText(QString("x = %1").arg(m_snapshot.current.value));
    } else {
        ui->xValue->setText("x = —");
    }
    ui->pswValue->setText(shown(m_snapshot.psw));

    bool running = m_snapshot.running;
    if (m_preview) {
        running = m_previewPlaying;
    }

    if (!connected) {
        ui->cpuStateLabel->setText("未连接");
    } else if (running) {
        ui->cpuStateLabel->setText("运行中");
    } else {
        ui->cpuStateLabel->setText("已暂停");
    }

    // 分别把就绪队列和阻塞队列转换成表格中的每一行。
    QVector<QStringList> rows;
    for (const auto &process : m_snapshot.ready) {
        rows.append({process.id + " · " + process.name, QString::number(process.priority),
                     QString::number(process.readyWaitTicks), QString::number(process.pc)});
    }
    fillTable(ui->readyTable, rows);

    rows.clear();
    for (const auto &process : m_snapshot.blocked) {
        rows.append({process.id + " · " + process.name, QString::number(process.priority),
                     QString::number(process.waitTicks), process.waitReason});
    }
    fillTable(ui->blockedTable, rows);

    if (connected) {
        const QString memoryText = QString("已用 %1 B · 空闲 %2 B")
                                       .arg(memoryUsed)
                                       .arg(qMax(0, m_snapshot.memoryBytes - memoryUsed));
        ui->memorySummary->setText(memoryText);
    } else {
        ui->memorySummary->setText("等待主存分区数据");
    }
    ui->memoryMap->setState(m_snapshot.memoryBytes,
                            m_snapshot.memory,
                            m_snapshot.instructionAddress,
                            m_snapshot.instructionBytes);

    // 设备占用信息由后端提供，前端只决定每一列显示什么文字。
    rows.clear();
    for (const auto &device : m_snapshot.devices) {
        QString ownerText = device.owner;
        QString remainingText = QString::number(device.remainingTicks);
        if (device.owner.isEmpty()) {
            ownerText = "空闲";
            remainingText = "—";
        }

        QString waitingText = "—";
        if (!device.waiting.isEmpty()) {
            waitingText = device.waiting.join(" → ");
        }

        rows.append({device.name, ownerText, shown(device.controller), remainingText, waitingText});
    }
    fillTable(ui->deviceTable, rows);

    for (int row = 0; row < m_snapshot.devices.size(); ++row) {
        QColor ownerColor("#a56c28");
        if (m_snapshot.devices[row].owner.isEmpty()) {
            ownerColor = QColor("#26856c");
        }
        ui->deviceTable->item(row, 1)->setForeground(ownerColor);
    }

    // 同一个时钟、进程和指令组合只记录一次，避免重复刷新产生重复轨迹。
    const QString key = QString::number(m_snapshot.tick) + '/' + m_snapshot.current.id + '/' +
                        m_snapshot.instruction;
    if (connected && !m_snapshot.current.id.isEmpty() && key != m_lastIntermediateKey) {
        m_intermediate.append({QString::number(m_snapshot.tick),
                               m_snapshot.instruction,
                               QString::number(m_snapshot.current.value)});
        if (m_intermediate.size() > 100) {
            m_intermediate.removeFirst();
        }
        m_lastIntermediateKey = key;
    }

    if (connected) {
        ui->xValue->setToolTip(shown(m_snapshot.current.id) + " 的当前计算结果");
    } else {
        ui->xValue->setToolTip("等待运行进程");
    }

    rows.clear();
    for (const auto &result : m_snapshot.results) {
        rows.append({result.process, QString::number(result.value), QString::number(result.tick)});
    }
    fillTable(ui->completedTable, rows);

    renderDirectory();
    renderEvents();

    // 两个模拟磁盘使用同样的绘制流程；先选控件，再读取对应磁盘状态。
    for (int diskIndex = 0; diskIndex < 2; ++diskIndex) {
        auto *map = ui->diskCMap;
        auto *label = ui->diskCSummary;
        QString diskLetter = "C";
        if (diskIndex != 0) {
            map = ui->diskDMap;
            label = ui->diskDSummary;
            diskLetter = "D";
        }

        Frontend::Disk disk;
        if (diskIndex < m_snapshot.disks.size()) {
            disk = m_snapshot.disks[diskIndex];
        }
        map->setDisk(disk);

        int used = 0;
        for (const auto &block : disk.blocks) {
            if (block.kind != Frontend::BlockKind::Free &&
                block.kind != Frontend::BlockKind::Unknown) {
                ++used;
            }
        }

        if (connected) {
            label->setText(QString("%1 盘 · 已用 %2 / %3 块")
                               .arg(disk.name)
                               .arg(used)
                               .arg(disk.blocks.size()));
        } else {
            label->setText(QString("%1 盘 · 等待磁盘状态").arg(diskLetter));
        }
    }

    ui->currentDirectoryLabel->setToolTip(m_snapshot.currentDirectory);
    const QString directoryText = ui->currentDirectoryLabel->fontMetrics().elidedText(
        m_snapshot.currentDirectory, Qt::ElideMiddle, 95);
    ui->currentDirectoryLabel->setText(directoryText);

    if (connected) {
        m_statusLabel->setText(
            QString("PCB：%1 / %2 · 空闲 %3 · %4")
                .arg(m_snapshot.pcbUsed).arg(m_snapshot.pcbCapacity)
                .arg(m_snapshot.pcbCapacity - m_snapshot.pcbUsed).arg(m_snapshot.allocationPolicy));
    } else {
        m_statusLabel->setText("等待内核接入");
    }
    updateControls();
}

// 根据连接状态和运行状态，决定哪些按钮可以点击。
void MainWindow::updateControls()
{
    const bool connected = m_snapshot.connected;

    bool running = m_snapshot.running;
    if (m_preview) {
        running = m_previewPlaying;
    }

    ui->startButton->setEnabled(connected && !running);
    if (m_preview && m_previewFrame == Frontend::PreviewFrameCount - 1) {
        ui->startButton->setText("重播");
    } else {
        ui->startButton->setText("启动");
    }

    ui->pauseButton->setEnabled(connected && running);
    const bool hasNextPreview = m_previewFrame < Frontend::PreviewFrameCount - 1;
    ui->stepButton->setEnabled(connected && !running && (!m_preview || hasNextPreview));
    ui->resetButton->setEnabled(connected);
    ui->executeButton->setEnabled(connected);
    m_speedSpin->setEnabled(m_preview || connected);
    ui->createProcessButton->setEnabled(connected);
    m_compactAction->setEnabled(!m_preview && connected && !running && m_snapshot.canCompactMemory);
}

// 开始运行：后端模式发送请求，样例模式启动定时播放。
void MainWindow::start()
{
    if (!ui->startButton->isEnabled()) {
        return;
    }
    if (!m_preview) {
        request("start", {{"intervalMs", m_speedSpin->value()}});
        return;
    }
    if (m_previewFrame == Frontend::PreviewFrameCount - 1) {
        m_previewFrame = 0;
        m_intermediate.clear();
        m_lastIntermediateKey.clear();
    }
    m_previewPlaying = true;
    m_previewTimer->start(m_speedSpin->value());
    m_snapshot = Frontend::previewSnapshot(m_previewFrame);
    render();
}

// 暂停运行：后端模式发送请求，样例模式停止定时播放。
void MainWindow::pause()
{
    if (!ui->pauseButton->isEnabled()) {
        return;
    }
    if (!m_preview) {
        request("pause");
        return;
    }
    m_previewTimer->stop();
    m_previewPlaying = false;
    render();
}

// 单步推进：后端执行一步，或者显示下一份样例。
void MainWindow::step()
{
    // 按钮不可用时，不执行单步操作。
    if (!ui->stepButton->isEnabled()) {
        return;
    }

    // 后端模式：只提出请求，真正的执行工作交给后端。
    if (!m_preview) {
        request("step");
        return;
    }

    // 样例预览模式：切换到下一份固定样例。
    advancePreview();
}

// 推进样例帧；到达最后一帧时停止自动播放。
void MainWindow::advancePreview()
{
    if (!m_preview) {
        return;
    }
    m_previewFrame = qMin(m_previewFrame + 1, Frontend::PreviewFrameCount - 1);
    if (m_previewFrame == Frontend::PreviewFrameCount - 1) {
        m_previewTimer->stop();
        m_previewPlaying = false;
    }
    m_snapshot = Frontend::previewSnapshot(m_previewFrame);
    render();
}

// 重置运行状态：后端模式先确认，样例模式回到第一帧。
void MainWindow::reset()
{
    if (!m_preview) {
        if (!m_snapshot.connected) {
            return;
        }
        if (QMessageBox::question(this,
                                  "重置模拟运行状态",
                                  "请求清空进程、主存和设备运行状态，并保留模拟磁盘文件？",
                                  QMessageBox::Yes | QMessageBox::Cancel,
                                  QMessageBox::Cancel) == QMessageBox::Yes) {
            request("reset", {{"preserveDisk", true}});
        }
        return;
    }
    m_previewTimer->stop();
    m_previewPlaying = false;
    m_previewFrame = 0;
    m_intermediate.clear();
    m_lastIntermediateKey.clear();
    m_uiEvents.clear();
    m_snapshot = Frontend::previewSnapshot(0);
    render();
}

// 发送操作请求的统一入口：检查模式和连接，再通知后端。
void MainWindow::request(const QString &action, const QVariantMap &parameters)
{
    // 样例模式只提示操作，不把请求传给后端。
    if (m_preview) {
        const QString message = "样例预览：" + action + " 仅展示操作入口，未执行模拟内核操作。";
        appendCommandOutput(message);
        addUiEvent(message);
        return;
    }
    // 尚未连接时只允许尝试刷新，其余操作不能发送。
    if (!m_snapshot.connected && action != "refresh") {
        appendCommandOutput("后端未连接，操作未发送。", true);
        return;
    }
    // 发出信号只表示已请求；执行结果要等待后端返回。
    emit actionRequested(action, parameters);
    addUiEvent("已发送请求：" + action + "，等待后端返回结果。");
}

// 在命令输出区追加一条消息，并滚动到最新内容。
void MainWindow::appendCommandOutput(const QString &text, bool error)
{
    QString displayedText = text;
    if (error) {
        displayedText.prepend("[错误] ");
    }
    ui->commandOutput->appendPlainText(displayedText);
    ui->commandOutput->moveCursor(QTextCursor::End);
}

// 记录一次界面操作，刷新事件列表和底部提示。
void MainWindow::addUiEvent(const QString &message)
{
    m_uiEvents.append({m_snapshot.tick, "界面", message});
    if (m_uiEvents.size() > 300) {
        m_uiEvents.removeFirst();
    }
    renderEvents();
    ui->statusbar->showMessage(message, 6000);
}

// 读取输入的命令，保存历史，并交给对应处理流程。
void MainWindow::submitCommand()
{
    const QString command = ui->commandInput->text().trimmed();
    if (command.isEmpty()) {
        return;
    }
    if (m_commandHistory.isEmpty() || m_commandHistory.last() != command) {
        m_commandHistory.append(command);
    }
    if (m_commandHistory.size() > 100) {
        m_commandHistory.removeFirst();
    }
    m_historyIndex = m_commandHistory.size();
    m_historyDraft.clear();
    ui->commandInput->clear();
    appendCommandOutput(m_snapshot.currentDirectory + " > " + command);
    if (command.compare("clear", Qt::CaseInsensitive) == 0) {
        ui->commandOutput->clear();
        return;
    }
    if (command.compare("help", Qt::CaseInsensitive) == 0) {
        appendCommandOutput(
            "文件：create / copy / delete / move / type / edit / change / format\n目录：makdir / "
            "chadir / rdir / deldir\n运行：输入可执行文件路径，例如 C:/bin/sum.e\n界面：help / "
            "clear；↑↓ 历史；Ctrl+L 聚焦；F5 启停；F10 单步。\n详细参数见“使用说明”。");
        return;
    }
    if (m_preview) {
        if (command.startsWith("type ") || command.startsWith("edit ")) {
            const QString path = command.mid(5).trimmed();
            if (!findFile(path)) {
                appendCommandOutput("样例中不存在该路径：" + path, true);
                return;
            }
            if (command.startsWith("edit ")) {
                openVirtualFile(path);
            } else {
                appendCommandOutput(m_previewEdits.value(path, Frontend::previewFileContent(path)));
            }
            return;
        }
        request("executeCommand", {{"command", command}});
        return;
    }
    request("executeCommand",
            {{"command", command}, {"workingDirectory", m_snapshot.currentDirectory},
             {"priority", m_prioritySpin->value()}});
}

// 处理命令输入框的上下方向键，用于浏览命令历史。
bool MainWindow::eventFilter(QObject *object, QEvent *event)
{
    if (object == ui->commandInput && event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);

        // 自动补全列表打开时，让 Qt 自己处理上下键选择。
        if (ui->commandInput->completer() && ui->commandInput->completer()->popup()->isVisible()) {
            return QMainWindow::eventFilter(object, event);
        }

        if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
            if (m_commandHistory.isEmpty()) {
                return true;
            }

            // 首次离开当前输入位置时，记住尚未提交的草稿。
            if (m_historyIndex == m_commandHistory.size()) {
                m_historyDraft = ui->commandInput->text();
            }

            int direction = 1;
            if (key->key() == Qt::Key_Up) {
                direction = -1;
            }
            m_historyIndex = qBound(0, m_historyIndex + direction, int(m_commandHistory.size()));

            if (m_historyIndex == m_commandHistory.size()) {
                ui->commandInput->setText(m_historyDraft);
            } else {
                ui->commandInput->setText(m_commandHistory[m_historyIndex]);
            }
            return true;
        }
    }
    return QMainWindow::eventFilter(object, event);
}

// 取得目录树中当前选中项的模拟路径。
QString MainWindow::selectedPath() const
{
    auto *item = ui->directoryTree->currentItem();
    if (item) {
        return item->data(0, Qt::UserRole).toString();
    }
    return QString();
}

// 按模拟路径查找当前状态中的文件或目录信息。
const Frontend::FileEntry *MainWindow::findFile(const QString &path) const
{
    for (const auto &entry : m_snapshot.files) {
        if (entry.path == path) {
            return &entry;
        }
    }
    return nullptr;
}

// 新建文件时确定目标目录；选中文件时使用它的父目录。
QString MainWindow::selectedDirectory() const
{
    const auto *file = findFile(selectedPath());
    if (!file) {
        return m_snapshot.currentDirectory;
    }

    if (file->directory) {
        return file->path;
    }
    return file->parentPath;
}

// 根据文件列表重建目录树，并应用搜索和隐藏文件设置。
void MainWindow::renderDirectory()
{
    const QString selection = selectedPath();

    // 记住原来展开的目录，刷新后尽量保留用户正在查看的位置。
    QSet<QString> expanded;
    for (QTreeWidgetItemIterator it(ui->directoryTree); *it; ++it) {
        if ((*it)->isExpanded()) {
            expanded.insert((*it)->data(0, Qt::UserRole).toString());
        }
    }

    QSignalBlocker blocker(ui->directoryTree);
    ui->directoryTree->clear();
    QHash<QString, QTreeWidgetItem *> items;

    // 先创建全部节点，再建立父子关系，后端不必按父目录在前的顺序返回。
    for (const auto &entry : m_snapshot.files) {
        auto *item = new QTreeWidgetItem;
        item->setText(0, entry.name);

        QString typeText = "读写";
        if (entry.directory) {
            typeText = "目录";
        } else if (entry.readOnly) {
            typeText = "只读";
        }
        item->setText(1, typeText);

        if (entry.directory) {
            item->setText(2, "—");
        } else {
            item->setText(2, QString::number(entry.bytes) + " B");
        }
        item->setData(0, Qt::UserRole, entry.path);

        QString accessText = "读写";
        if (entry.readOnly) {
            accessText = "只读";
        }
        QString hiddenText;
        if (entry.hidden) {
            hiddenText = " · 隐藏";
        }
        item->setToolTip(
            0,
            entry.path +
                QString("\n首块：%1\n%2%3").arg(entry.firstBlock).arg(accessText, hiddenText));

        auto iconType = QStyle::SP_FileIcon;
        if (entry.directory) {
            iconType = QStyle::SP_DirIcon;
        }
        item->setIcon(0, style()->standardIcon(iconType));
        items.insert(entry.path, item);
    }

    for (const auto &entry : m_snapshot.files) {
        auto *item = items.value(entry.path);

        // 父目录链出现循环时，把节点放到顶层，避免界面无限查找父目录。
        QSet<QString> ancestors{entry.path};
        QString parentPath = entry.parentPath;
        bool cycle = false;
        while (!parentPath.isEmpty()) {
            if (ancestors.contains(parentPath)) {
                cycle = true;
                break;
            }

            ancestors.insert(parentPath);
            const auto *parent = findFile(parentPath);
            if (parent) {
                parentPath = parent->parentPath;
            } else {
                parentPath = QString();
            }
        }

        if (!cycle && items.contains(entry.parentPath)) {
            items.value(entry.parentPath)->addChild(item);
        } else {
            ui->directoryTree->addTopLevelItem(item);
        }
    }

    // 递归检查子节点：子文件匹配时，也要保留通往它的父目录。
    const QString filter = ui->fileSearch->text().trimmed();
    auto visible = [&](auto &&self, QTreeWidgetItem *item) -> bool {
        const auto *entry = findFile(item->data(0, Qt::UserRole).toString());
        bool match = filter.isEmpty() ||
                     item->data(0, Qt::UserRole).toString().contains(filter, Qt::CaseInsensitive);
        for (int i = 0; i < item->childCount(); ++i) {
            if (self(self, item->child(i))) {
                match = true;
            }
        }

        if (entry && entry->hidden && !m_showHidden) {
            match = false;
        }
        item->setHidden(!match);
        item->setExpanded(!filter.isEmpty() ||
                          expanded.contains(item->data(0, Qt::UserRole).toString()) ||
                          expanded.isEmpty());

        if (item->data(0, Qt::UserRole).toString() == selection && match) {
            ui->directoryTree->setCurrentItem(item);
        }
        return match;
    };

    for (int i = 0; i < ui->directoryTree->topLevelItemCount(); ++i) {
        visible(visible, ui->directoryTree->topLevelItem(i));
    }
    updateControls();
}

// 合并后端事件与界面事件，再按照筛选条件显示。
void MainWindow::renderEvents()
{
    QVector<Frontend::Event> events = m_snapshot.events;
    events += m_uiEvents;
    QVector<QStringList> rows;
    const QString category = ui->eventFilterCombo->currentText(), search = ui->eventSearch->text();
    // 保留后端事件顺序；时钟可能因重置变小，不能单纯按时钟排序。
    for (const auto &event : events) {
        if (category != "全部" && category != event.category) {
            continue;
        }
        if (!search.isEmpty() && !event.message.contains(search, Qt::CaseInsensitive) &&
            !event.category.contains(search, Qt::CaseInsensitive)) {
            continue;
        }
        rows.append({QString::number(event.tick), event.category, event.message});
    }
    fillTable(ui->eventTable, rows);
}

// 检查目录树选中项，并打开其中的普通文件。
void MainWindow::openSelectedFile()
{
    const QString path = selectedPath();
    const auto *entry = findFile(path);
    if (entry && !entry->directory) {
        openVirtualFile(path);
    }
}

// 打开模拟文件：样例内容直接读取，后端内容需要先发送读取请求。
void MainWindow::openVirtualFile(const QString &path)
{
    if (m_editors.value(path)) {
        m_editors[path]->show();
        m_editors[path]->raise();
        m_editors[path]->activateWindow();
        return;
    }
    const auto *entry = findFile(path);
    if (!entry || entry->directory) {
        appendCommandOutput("请选择一个模拟文件。", true);
        return;
    }
    if (m_preview) {
        openEditor(
            path, m_previewEdits.value(path, Frontend::previewFileContent(path)), entry->readOnly);
    } else {
        request("readFile", {{"path", path}});
    }
}

// 接收后端返回的文件内容，交给编辑窗口显示。
void MainWindow::showFileContent(const QString &path, const QString &content, bool readOnly)
{
    // 已切回样例预览时，忽略迟到的后端响应，避免混入真实数据。
    if (!m_preview) {
        openEditor(path, content, readOnly);
    }
}

// 创建或复用编辑窗口，连接保存和运行操作。
void MainWindow::openEditor(const QString &path, const QString &content, bool readOnly)
{
    if (auto *existing = m_editors.value(path).data()) {
        existing->show();
        existing->raise();
        return;
    }
    auto *editor = new FileEditorDialog(path, content, readOnly, this);
    m_editors.insert(path, editor);
    const bool previewSource = m_preview;
    connect(editor,
            &FileEditorDialog::saveRequested,
            this,
            [this, editor, previewSource](const QString &p, const QString &text) {
                if (previewSource != m_preview) {
                    editor->acknowledgeSave(false, "数据来源已经改变，请重新打开文件。");
                    return;
                }
                if (previewSource) {
                    m_previewEdits.insert(p, text);
                    editor->acknowledgeSave(true,
                                            "已保存到本次样例预览会话；未写入任何实际磁盘文件。");
                    addUiEvent("样例会话保存：" + p);
                } else if (!m_snapshot.connected) {
                    editor->acknowledgeSave(false, "后端已断开，内容尚未保存。");
                } else {
                    request("saveFile", {{"path", p}, {"content", text}});
                }
            });
    connect(editor, &FileEditorDialog::runRequested, this, [this, previewSource](const QString &p) {
        if (previewSource == m_preview) {
            request("runFile", {{"path", p}, {"priority", m_prioritySpin->value()}});
        }
    });
    // 真实编辑器关闭时，通知后端从打开文件表中移除对应记录。
    connect(editor, &FileEditorDialog::fileClosed, this, [this, previewSource](const QString &p) {
        if (!previewSource) {
            request("closeFile", {{"path", p}});
        }
    });
    editor->show();
}

// 把后端返回的保存结果交给编辑窗口确认。
void MainWindow::acknowledgeFileSave(const QString &path, bool success, const QString &message)
{
    if (m_preview) {
        return;
    }
    if (auto *editor = m_editors.value(path).data()) {
        editor->acknowledgeSave(success, message);
    }
    appendCommandOutput(message, !success);
}

// 只有选中 .e 程序文件时，才发送创建进程的请求。
void MainWindow::runSelectedFile()
{
    const auto *entry = findFile(selectedPath());
    if (!entry || entry->directory || !entry->name.endsWith(".e", Qt::CaseInsensitive)) {
        return;
    }
    request("runFile", {{"path", entry->path}, {"priority", m_prioritySpin->value()}});
}

// 样例文档独立保存在前端会话；不改变磁盘分配或进程运行状态。
void MainWindow::applyPreviewFiles()
{
    if (!m_preview) {
        return;
    }
    for (const auto &entry : m_previewFiles) {
        bool found = false;
        for (auto &file : m_snapshot.files) {
            if (file.path == entry.path) {
                file = entry;
                found = true;
                break;
            }
        }
        if (!found) {
            m_snapshot.files.append(entry);
        }
    }
    if (!m_snapshot.results.isEmpty()) {
        QString output = "# 固定样例结果，未执行模拟程序\n";
        for (const auto &result : m_snapshot.results) {
            output += result.sourcePath + "  x=" + QString::number(result.value) + '\n';
        }
        m_previewEdits.insert(m_snapshot.outputPath, output);
    }
    for (auto &file : m_snapshot.files) {
        if (m_previewEdits.contains(file.path)) {
            file.bytes = m_previewEdits.value(file.path).toUtf8().size();
        }
    }
}

void MainWindow::showProgramDialog()
{
    if (m_programDialog) {
        m_programDialog->show();
        m_programDialog->raise();
        return;
    }
    auto *dialog = new ProgramDialog(selectedDirectory(), m_prioritySpin->value(), this);
    m_programDialog = dialog;
    connect(dialog, &ProgramDialog::submitRequested, this,
            [this, dialog](const QString &path, const QString &content, int priority, bool createProcess) {
        const bool overwrite = findFile(path) != nullptr;
        if (overwrite && QMessageBox::question(this, "同名文件", "模拟文件已存在，是否覆盖？",
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) {
            dialog->acknowledge(false, "已取消覆盖，保留当前编辑内容。");
            return;
        }
        if (m_preview) {
            const int slash = path.lastIndexOf('/');
            QString parent = path.left(slash);
            if (parent.endsWith(':')) {
                parent += '/';
            }
            const auto *directory = findFile(parent);
            if (!directory || !directory->directory) {
                dialog->acknowledge(false, "样例模式请使用现有模拟目录，例如 C:/bin/new.e。");
                return;
            }
            const auto *existing = findFile(path);
            if (existing && existing->readOnly) {
                dialog->acknowledge(false, "该样例文件是只读文件。");
                return;
            }
            m_previewEdits.insert(path, content);
            Frontend::FileEntry entry{path, parent, path.mid(slash + 1), false,
                                      int(content.toUtf8().size()), -1};
            bool replaced = false;
            for (auto &file : m_previewFiles) {
                if (file.path == path) {
                    file = entry;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                m_previewFiles.append(entry);
            }
            render();
            QString message = "已保存到样例会话，未分配盘块或执行程序。";
            if (createProcess) {
                message += "创建真实进程需要接入后端。";
            }
            dialog->acknowledge(true, message);
            return;
        }
        if (!m_snapshot.connected) {
            dialog->acknowledge(false, "后端未连接，请保留草稿，连接后再提交。");
            return;
        }
        // 一个请求完成保存与可选创建，后端必须先保存成功再创建进程。
        request("createProgram", {{"path", path}, {"content", content},
            {"priority", priority}, {"createProcess", createProcess}, {"overwrite", overwrite}});
    });
    dialog->show();
}

void MainWindow::acknowledgeProgramCreation(const QString &path, bool success, const QString &message)
{
    if (m_preview) {
        return;
    }
    if (m_programDialog && m_programDialog->submittedPath() == path) {
        m_programDialog->acknowledge(success, message);
    }
    appendCommandOutput(message, !success);
}

void MainWindow::acknowledgeConfiguration(bool success, const QString &message)
{
    if (!m_preview) {
        m_resourceDialog->showResult(message);
        appendCommandOutput(message, !success);
    }
}

void MainWindow::showRunDialog()
{
    if (m_runDialog) {
        m_runDialog->show();
        m_runDialog->raise();
        return;
    }
    auto *dialog = new QDialog(this);
    dialog->setObjectName("createProcessDialog");
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("从已保存程序创建进程");
    dialog->resize(530, 250);
    m_runDialog = dialog;
    auto *form = new QFormLayout(dialog);
    auto *path = new QComboBox(dialog);
    path->setObjectName("runProgramPath");
    path->setEditable(true);
    for (const auto &entry : m_snapshot.files) {
        if (!entry.directory && entry.name.endsWith(".e", Qt::CaseInsensitive)) {
            path->addItem(entry.path);
        }
    }
    if (selectedPath().endsWith(".e", Qt::CaseInsensitive)) {
        path->setCurrentText(selectedPath());
    }
    auto *priority = new QSpinBox(dialog);
    priority->setObjectName("runPriorityInput");
    priority->setRange(0, 99);
    priority->setValue(m_prioritySpin->value());
    form->addRow("程序路径", path);
    form->addRow("优先级", priority);
    auto *hint = new QLabel("创建后进入就绪队列；使用“启动”或“单步”推进执行。", dialog);
    hint->setWordWrap(true);
    if (m_preview) {
        hint->setText("样例预览不会创建真实进程；可查看操作入口。" + hint->text());
    }
    form->addRow(hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("请求创建进程");
    buttons->button(QDialogButtonBox::Ok)->setObjectName("confirmCreateProcessButton");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    connect(buttons, &QDialogButtonBox::accepted, this, [this, dialog, path, priority, hint] {
        const QString filename = path->currentText().trimmed();
        if (!filename.endsWith(".e", Qt::CaseInsensitive)) {
            hint->setText("请选择或填写 .e 程序的模拟路径。");
            return;
        }
        request("runFile", {{"path", filename}, {"priority", priority->value()}});
        dialog->accept();
    });
    dialog->show();
}

void MainWindow::showPcbPool()
{
    QVector<QStringList> rows;
    for (const auto &id : m_snapshot.freePcbIds) {
        rows.append({id, "空白 PCB", "尚未分配给进程"});
    }
    if (m_snapshot.freePcbIds.isEmpty()) {
        rows.append({"—", "空白链明细", "后端未提供或当前无空白 PCB"});
    }
    auto append = [&rows](const Frontend::Process &p, const QString &state) {
        rows.append({p.id, state, p.name});
    };
    if (!m_snapshot.current.id.isEmpty()) {
        append(m_snapshot.current, "运行");
    }
    for (const auto &p : m_snapshot.ready) {
        append(p, "就绪");
    }
    for (const auto &p : m_snapshot.blocked) {
        append(p, "阻塞");
    }
    showTable(QString("PCB 池 · 已用 %1 / %2 · 空闲 %3")
        .arg(m_snapshot.pcbUsed).arg(m_snapshot.pcbCapacity)
        .arg(m_snapshot.pcbCapacity - m_snapshot.pcbUsed), {"PCB / 进程", "归属", "说明"}, rows);
}

void MainWindow::showSystemArea()
{
    QVector<QStringList> rows;
    for (const auto &area : m_snapshot.systemAreas) {
        rows.append({area.name, QString::number(area.usedBytes),
                     QString::number(area.capacityBytes), area.detail});
    }
    if (rows.isEmpty()) {
        rows.append({"等待后端", "—", "—", "系统区应提供 PCB 区、分配表及文件缓冲区的统计"});
    }
    showTable("系统区分配 · 与用户区独立统计", {"区域", "已用 / B", "容量 / B", "说明"}, rows);
}

void MainWindow::showInterrupts()
{
    QVector<QStringList> rows{{"绝对时钟", QString::number(m_snapshot.tick)},
        {"相对时钟 / 剩余时间片", QString::number(m_snapshot.quantumRemaining)},
        {"轮转时间片", QString::number(m_snapshot.quantum)},
        {"PSW", shown(m_snapshot.psw)}};
    for (const auto &event : m_snapshot.interrupts) {
        rows.append({QString("%1 tick · %2").arg(event.tick).arg(event.category), event.message});
    }
    if (m_snapshot.interrupts.isEmpty()) {
        rows.append(QStringList{"中断事件", "后端未提供事件记录；不等于无中断"});
    }
    showTable("中断与时钟 · 先检测 PSW，再取指执行", {"项目 / 时刻", "状态 / 处理"}, rows);
}

// 询问名称、检查输入，再请求新建模拟文件或目录。
void MainWindow::createEntry(bool directory)
{
    if (!m_snapshot.connected) {
        addUiEvent("后端尚未连接。");
        return;
    }

    QString title = "新建模拟文件";
    if (directory) {
        title = "新建模拟目录";
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this,
                                               title,
                                               "父目录：" + selectedDirectory() +
                                                   "\n名称（文件名及属性规则由后端校验）：",
                                               QLineEdit::Normal,
                                               {},
                                               &ok)
                             .trimmed();

    if (!ok || name.isEmpty()) {
        return;
    }

    // 这里仅接收名称；路径和文件属性的完整规则仍由后端校验。
    if (name.contains('/') || name.contains('\\') || name == "." || name == "..") {
        QMessageBox::information(this, "名称无效", "这里填写名称，不要填写路径。");
        return;
    }

    const QString parent = selectedDirectory();
    QString path = parent;
    if (!parent.endsWith('/')) {
        path += "/";
    }
    path += name;

    if (directory) {
        request("createDirectory", {{"path", path}});
    } else {
        request("createFile", {{"path", path}});
    }
}

// 为目录树选中项创建右键菜单，并连接相应操作。
void MainWindow::directoryContextMenu(const QPoint &position)
{
    if (auto *item = ui->directoryTree->itemAt(position)) {
        ui->directoryTree->setCurrentItem(item);
    }

    const auto *selected = findFile(selectedPath());
    if (!selected) {
        return;
    }

    // 菜单回调保存目录项的副本，避免后续刷新使原来的指针失效。
    const Frontend::FileEntry entry = *selected;
    QMenu menu(this);

    if (!entry.directory) {
        menu.addAction("查看 / 编辑", this, &MainWindow::openSelectedFile);
        auto *run = menu.addAction("作为进程运行", this, &MainWindow::runSelectedFile);
        run->setEnabled(entry.name.endsWith(".e", Qt::CaseInsensitive));
    } else {
        menu.addAction("设为当前目录", this, [this, entry] {
            request("changeDirectory", {{"path", entry.path}});
        });
    }

    menu.addSeparator();
    menu.addAction("新建文件…", this, [this] {
        createEntry(false);
    });
    menu.addAction("新建目录…", this, [this] {
        createEntry(true);
    });

    // 模拟盘根目录不提供复制、移动和删除入口。
    if (!entry.parentPath.isEmpty()) {
        menu.addSeparator();
        if (!entry.directory) {
            for (bool move : {false, true}) {
                QString menuText = "复制到…";
                if (move) {
                    menuText = "移动到…";
                }

                menu.addAction(menuText, this, [this, entry, move] {
                    QString title = "复制模拟文件";
                    if (move) {
                        title = "移动模拟文件";
                    }

                    bool ok;
                    const QString destination =
                        QInputDialog::getText(this,
                                              title,
                                              "目标完整路径（例如 D:/doc/msg）：",
                                              QLineEdit::Normal,
                                              {},
                                              &ok)
                            .trimmed();

                    if (ok && !destination.isEmpty()) {
                        QString action = "copyEntry";
                        if (move) {
                            action = "moveEntry";
                        }
                        request(action, {{"source", entry.path}, {"destination", destination}});
                    }
                });
            }
        }

        menu.addAction("删除…", this, [this, entry] {
            if (m_preview) {
                request("deleteEntry", {{"path", entry.path}, {"recursive", entry.directory}});
                return;
            }

            QString question = "请求删除 " + entry.path;
            if (entry.directory) {
                question += " 及其内容？";
            } else {
                question += "？";
            }

            const auto answer = QMessageBox::question(this,
                                                      "删除模拟文件",
                                                      question,
                                                      QMessageBox::Yes | QMessageBox::Cancel,
                                                      QMessageBox::Cancel);
            if (answer == QMessageBox::Yes) {
                request("deleteEntry", {{"path", entry.path}, {"recursive", entry.directory}});
            }
        });
    }

    menu.addSeparator();
    menu.addAction("属性…", this, [this, entry] {
        showFileProperties(entry);
    });
    menu.exec(ui->directoryTree->viewport()->mapToGlobal(position));
}

// 显示模拟文件属性；点击应用时发送属性修改请求。
void MainWindow::showFileProperties(const Frontend::FileEntry &entry)
{
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("模拟文件属性");
    auto *form = new QFormLayout(dialog);
    auto *path = new QLabel(entry.path, dialog);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow("路径", path);
    QString typeText = "文本 / 程序文件";
    if (entry.directory) {
        typeText = "目录";
    }
    form->addRow("类型", new QLabel(typeText, dialog));
    form->addRow("长度", new QLabel(QString::number(entry.bytes) + " B", dialog));
    form->addRow("起始盘块", new QLabel(QString::number(entry.firstBlock), dialog));
    auto *readOnly = new QCheckBox("只读", dialog);
    readOnly->setChecked(entry.readOnly);
    auto *hidden = new QCheckBox("隐藏", dialog);
    hidden->setChecked(entry.hidden);
    form->addRow("属性", readOnly);
    form->addRow({}, hidden);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, dialog);
    form->addRow(buttons);
    connect(buttons->button(QDialogButtonBox::Apply),
            &QPushButton::clicked,
            this,
            [this, entry, readOnly, hidden] {
                request("changeAttributes",
                        {{"path", entry.path},
                         {"readOnly", readOnly->isChecked()},
                         {"hidden", hidden->isChecked()}});
            });
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    dialog->show();
}

// 创建通用详情表格窗口，供进程、内存和磁盘详情复用。
void MainWindow::showTable(const QString &title,
                           const QStringList &headers,
                           const QVector<QStringList> &rows,
                           int selected)
{
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    dialog->resize(780, 480);
    dialog->setMinimumSize(560, 320);
    auto *root = new QVBoxLayout(dialog);
    QString sourceName = "后端数据";
    if (m_preview) {
        sourceName = "样例预览";
    }
    root->addWidget(new QLabel(
        QString("%1 · 时钟 %2 tick 的状态快照").arg(sourceName).arg(m_snapshot.tick), dialog));
    auto *table = new QTableWidget(dialog);
    table->setColumnCount(int(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setDefaultSectionSize(100);
    fillTable(table, rows);
    table->resizeColumnsToContents();
    for (int col = 0; col < table->columnCount() - 1; ++col) {
        table->setColumnWidth(col, qBound(68, table->columnWidth(col) + 14, 280));
    }
    if (selected >= 0 && selected < rows.size()) {
        table->selectRow(selected);
        table->scrollToItem(table->item(selected, 0));
    }
    root->addWidget(table, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    dialog->show();
}

// 把选中进程的 PCB 信息整理成详情表格。
void MainWindow::showProcessDetails(QTableWidget *table,
                                    const QVector<Frontend::Process> &processes)
{
    const int index = table->currentRow();
    if (index < 0 || index >= processes.size()) {
        return;
    }
    const auto &p = processes[index];
    showTable("PCB · " + p.id,
              {"字段", "值"},
              {{"进程标识", p.id},
               {"程序", p.name},
               {"源文件", p.sourcePath},
               {"状态", p.state},
                {"优先级", QString::number(p.priority)},
                {"就绪等待 / tick", QString::number(p.readyWaitTicks)},
                {"已执行 / tick", QString::number(p.executedTicks)},
                {"程序起始地址", QString::number(p.memoryStart)},
                {"程序区域 / B", QString::number(p.memoryLength)},
               {"PC", QString::number(p.pc)},
               {"x", QString::number(p.value)},
               {"等待时间", QString::number(p.waitTicks)},
               {"阻塞原因", shown(p.waitReason)}});
}

// 把各个内存分区的地址、大小和占用者整理成详情表格。
void MainWindow::showPartitions(int selected)
{
    QVector<QStringList> rows;
    for (const auto &region : m_snapshot.memory) {
        QString ownerText = region.owner;
        if (region.owner.isEmpty()) {
            ownerText = "空闲";
        }
        rows.append({QString::number(region.start),
                     QString::number(region.start + region.length - 1),
                     QString::number(region.length),
                     ownerText});
    }

    showTable("主存分区表 · 用户区 " + QString::number(m_snapshot.memoryBytes) + " B",
              {"起始地址", "结束地址", "长度 / B", "占用进程"},
              rows,
              selected);
}

// 显示指定模拟磁盘的盘块和 FAT 链接信息。
void MainWindow::showDisk(int diskIndex, int selected)
{
    if (diskIndex < 0 || diskIndex >= m_snapshot.disks.size()) {
        return;
    }

    const auto &disk = m_snapshot.disks[diskIndex];
    QVector<QStringList> rows;
    for (int i = 0; i < disk.blocks.size(); ++i) {
        const auto &block = disk.blocks[i];
        QString nextBlockText;
        if (block.kind == Frontend::BlockKind::Free || block.kind == Frontend::BlockKind::Unknown) {
            nextBlockText = "—";
        } else if (block.next < 0) {
            nextBlockText = "结束 / 无后继";
        } else {
            nextBlockText = QString::number(block.next);
        }

        const QString byteRange = QString::number(i * disk.blockBytes) + "–" +
                                  QString::number((i + 1) * disk.blockBytes - 1);
        rows.append({QString::number(i),
                     Frontend::blockKindName(block.kind),
                     shown(block.owner),
                     nextBlockText,
                     byteRange});
    }

    showTable(disk.name + " 盘 · 磁盘块与 FAT",
              {"块号", "类型", "文件 / 目录归属", "FAT 下一块", "字节地址"},
              rows,
              selected);
}

// 显示后端提供的已打开文件表。
void MainWindow::showOpenFiles()
{
    QVector<QStringList> rows;
    for (const auto &file : m_snapshot.openFiles) {
        rows.append({file.path, file.mode, file.owner, QString::number(file.position)});
    }
    showTable("打开文件表", {"文件路径", "打开方式", "占用进程", "读写位置"}, rows);
}

// 把当前事件列表导出为用户选定的 CSV 文件。
void MainWindow::exportEvents()
{
    const QString path = QFileDialog::getSaveFileName(
        this, "导出当前筛选的事件记录", "系统事件.csv", "CSV 文件 (*.csv)");
    if (path.isEmpty()) {
        return;
    }
    QByteArray data("\xEF\xBB\xBF");
    data += "\"数据来源\",\"时钟\",\"分类\",\"事件\"\r\n";
    for (int row = 0; row < ui->eventTable->rowCount(); ++row) {
        QString sourceName = "后端数据";
        if (m_preview) {
            sourceName = "固定样例";
        }
        QStringList cells{csvCell(sourceName)};
        for (int col = 0; col < 3; ++col) {
            cells.append(csvCell(ui->eventTable->item(row, col)->text()));
        }
        data += (cells.join(',') + "\r\n").toUtf8();
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        QMessageBox::warning(this, "导出失败", file.errorString());
        return;
    }
    ui->statusbar->showMessage("事件记录已导出到 " + path, 7000);
}

// 打开使用说明，介绍界面操作和模拟指令。
void MainWindow::showHelp()
{
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("使用说明 · 操作与命令");
    dialog->resize(760, 590);
    auto *root = new QVBoxLayout(dialog);
    auto *text = new QPlainTextEdit(dialog);
    text->setReadOnly(true);
    text->setPlainText(
        "操作系统模拟器\n\n"
        "【数据来源】\n"
        "样例预览：播放 5 个固定状态，便于检查和演示前端；并不执行调度、内存分配或 FAT 读写。\n"
        "后端数据：操作发送给实际模拟内核；寄存器、队列、资源占用等均由后端返回。\n"
        "系统时钟是模拟 tick，不是电脑的现实时间。C/D 盘与内存均为模拟资源。\n\n"
        "【操作】\n顶部“新建程序”可编写文本并保存，或请求保存后创建进程。\n"
        "“创建进程”选择已保存的 .e 文件；命令框旁可设置默认优先级。\n"
        "创建进程后进入就绪队列；启动 / 单步才会推进 CPU，优先级不替代轮转调度。\n"
        "F5 启动 / 暂停；F10 单步；Ctrl+L 聚焦命令行；↑↓ 浏览命令历史。\n"
        "Ctrl+J 显示日志；Ctrl+F 显示文件搜索。速度和数据来源在“运行 → 设置”中调整。\n"
        "双击进程查看 PCB；双击完成结果查看源文件与 x；点击主存或磁盘块查看详情。\n"
        "双击模拟文件打开编辑器；文件编辑器中 Ctrl+S 保存。只读文件不能修改。\n"
        "右键目录或文件可新建、复制、移动、删除、修改属性；“查看”菜单可显示隐藏文件。\n"
        "样例预览里的编辑仅保存在当前会话内，不会写入真实磁盘。\n\n"
        "【课件命令】\n"
        "create 文件名                  建立文件\n"
        "copy 源文件 目标文件           拷贝文件\n"
        "delete 文件名                  删除文件\n"
        "move 源文件 目标文件           移动文件\n"
        "type 文件名 / edit 文件名      查看 / 编辑\n"
        "change 文件名 属性             更改只读、隐藏属性\n"
        "format 盘符                    格式化模拟磁盘\n"
        "makdir 目录 / chadir 目录      建立 / 切换目录\n"
        "rdir 目录 / deldir 目录        删除空目录 / 递归删除目录\n"
        "可执行文件完整路径             创建对应进程\n"
        "help / clear                   界面帮助 / 清空命令显示\n\n"
        "【程序指令】\nx=?;  x++;  x--;  !A3;  !B2;  !C1;  gob;  end.;\n"
        "【课程参数】\n默认用户区 512 B；PCB 最多 10 个；轮转时间片 5 tick。\n"
        "最优适应分配、相邻空闲区合并与内存保护；拼接请求由后端实现。\n"
        "运行设置中可查看课程基线与扩展资源配置；应用需要后端支持。\n"
        "查看菜单提供 PCB 空白链、系统区、中断与时钟以及 out 结果文件。\n"
        "gob; 回到第一句；!A3; 是申请 A 类设备使用 3 tick，不是指定 A3。\n"
        "end.; 应产生结束软中断，写出源文件路径与结果，再回收、调度。\n"
        "A 类设备 3 个，B 类 2 个，C 类 1 个，控制器 2 个。\n"
        "C/D 盘各 128 块，每块 64 B；0–1 块 FAT，2 块根目录。\n");
    root->addWidget(text);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    dialog->show();
}

// 关闭主窗口前，先处理尚未关闭的文件编辑窗口。
void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_programDialog && !m_programDialog->close()) {
        event->ignore();
        return;
    }
    for (const auto &editor : std::as_const(m_editors)) {
        if (editor && !editor->close()) {
            event->ignore();
            return;
        }
    }
    m_previewTimer->stop();
    event->accept();
}

// 根据窗口高度，在普通布局与紧凑布局之间切换。
void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    const bool compact = height() < 820;
    if (compact == m_compact) {
        return;
    }

    m_compact = compact;
    setProperty("compact", compact);

    // 窗口较矮时减少留白；正常高度使用较宽松的间距。
    int mainMargin = 12;
    int mainSpacing = 6;
    int groupMargin = 10;
    int groupSpacing = 5;
    int cardMargin = 8;
    if (compact) {
        mainMargin = 8;
        mainSpacing = 4;
        groupMargin = 6;
        groupSpacing = 3;
        cardMargin = 6;
    }

    ui->mainLayout->setContentsMargins(mainMargin, mainMargin, mainMargin, mainMargin);
    ui->mainLayout->setSpacing(mainSpacing);

    for (const QString &name : {"systemColumn", "resultsColumn", "filesColumn"}) {
        if (auto *layout = findChild<QLayout *>(name)) {
            layout->setSpacing(mainSpacing);
        }
    }

    for (auto *layout : findChildren<QLayout *>()) {
        if (layout->objectName().endsWith("GroupLayout")) {
            layout->setContentsMargins(groupMargin, groupMargin, groupMargin, groupMargin);
            layout->setSpacing(groupSpacing);
        } else if (layout->objectName().endsWith("CardLayout")) {
            layout->setContentsMargins(cardMargin, cardMargin, cardMargin, cardMargin);
        }
    }

    // 将两种尺寸下的控件高度分别列出，避免每个参数都写条件表达式。
    if (compact) {
        ui->cpuGroup->setMaximumHeight(112);
        for (auto *table : {ui->readyTable, ui->blockedTable}) {
            table->setMinimumHeight(62);
            table->setMaximumHeight(QWIDGETSIZE_MAX);
        }
        ui->memoryMap->setFixedHeight(52);
        ui->deviceTable->setMinimumHeight(190);
        ui->deviceTable->setMaximumHeight(190);
        ui->deviceTable->verticalHeader()->setDefaultSectionSize(18);
        ui->directoryTree->setMinimumHeight(75);
        ui->commandOutput->setMinimumHeight(52);
        ui->commandOutput->setMaximumHeight(66);
        ui->commandGroup->setMaximumHeight(155);
        ui->diskCMap->setFixedHeight(80);
        ui->diskDMap->setFixedHeight(80);
        ui->completedTable->setMinimumHeight(65);
    } else {
        ui->cpuGroup->setMaximumHeight(180);
        for (auto *table : {ui->readyTable, ui->blockedTable}) {
            table->setMinimumHeight(95);
            table->setMaximumHeight(QWIDGETSIZE_MAX);
        }
        ui->memoryMap->setFixedHeight(66);
        ui->deviceTable->setMinimumHeight(215);
        ui->deviceTable->setMaximumHeight(QWIDGETSIZE_MAX);
        ui->deviceTable->verticalHeader()->setDefaultSectionSize(22);
        ui->directoryTree->setMinimumHeight(105);
        ui->commandOutput->setMinimumHeight(78);
        ui->commandOutput->setMaximumHeight(104);
        ui->commandGroup->setMaximumHeight(180);
        ui->diskCMap->setFixedHeight(104);
        ui->diskDMap->setFixedHeight(104);
        ui->completedTable->setMinimumHeight(90);
    }

    ui->eventTable->setMinimumHeight(115);
    setStyleSheet(Style);
}
