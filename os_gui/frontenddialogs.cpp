#include "frontenddialogs.h"
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ProgramDialog::ProgramDialog(const QString &directory, int priority, QWidget *parent)
    : QDialog(parent)
{
    setObjectName("programDialog");
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("新建模拟程序");
    resize(730, 610);
    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    QString base = directory;
    if (!base.endsWith('/')) {
        base += '/';
    }
    m_path = new QLineEdit(base + "new.e", this);
    m_path->setObjectName("programPathInput");
    m_priority = new QSpinBox(this);
    m_priority->setObjectName("programPriorityInput");
    m_priority->setRange(0, 99);
    m_priority->setValue(priority);
    m_priority->setToolTip("进程属性；课程模式仍采用 5 tick 时间片轮转。");
    m_examples = new QComboBox(this);
    m_examples->setObjectName("programExampleCombo");
    m_examples->addItem("计算示例", "x=6;\nx++;\nx--;\nend.;\n");
    m_examples->addItem("设备请求示例", "x=3;\n!A3;\nx++;\nend.;\n");
    m_examples->addItem("循环示例（需暂停或重置）", "x=0;\nx++;\ngob;\n");
    form->addRow("模拟文件路径", m_path);
    form->addRow("进程优先级", m_priority);
    form->addRow("插入示例", m_examples);
    root->addLayout(form);
    auto *hint = new QLabel("x=?;  赋值一位数　x++; / x--;  加减一\n"
                           "!A3;  申请 A 类设备使用 3 tick　gob;  回第一句\n"
                           "end.;  结束，后端将源文件路径与结果写入 out 文件。", this);
    hint->setWordWrap(true);
    root->addWidget(hint);
    m_code = new QPlainTextEdit(this);
    m_code->setObjectName("programCodeEditor");
    m_code->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_code->setPlainText(m_examples->currentData().toString());
    m_savedContent = m_code->toPlainText();
    root->addWidget(m_code, 1);
    m_feedback = new QLabel("模拟程序文本，不是 C/C++。保存与创建进程均等待后端确认。", this);
    m_feedback->setObjectName("programFeedback");
    m_feedback->setWordWrap(true);
    root->addWidget(m_feedback);
    auto *buttons = new QHBoxLayout;
    m_save = new QPushButton("仅保存程序", this);
    m_save->setObjectName("saveProgramButton");
    m_create = new QPushButton("保存并创建进程", this);
    m_create->setObjectName("createProgramProcessButton");
    auto *close = new QPushButton("关闭", this);
    buttons->addStretch();
    buttons->addWidget(m_save);
    buttons->addWidget(m_create);
    buttons->addWidget(close);
    root->addLayout(buttons);
    connect(m_save, &QPushButton::clicked, this, [this] { submit(false); });
    connect(m_create, &QPushButton::clicked, this, [this] { submit(true); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    connect(m_examples, &QComboBox::activated, this, [this] {
        if (m_code->toPlainText() != m_savedContent &&
            QMessageBox::question(this, "替换编辑内容", "使用示例替换当前未保存内容？") != QMessageBox::Yes) {
            return;
        }
        m_code->setPlainText(m_examples->currentData().toString());
    });
}

QString ProgramDialog::submittedPath() const
{
    return m_submittedPath;
}

void ProgramDialog::submit(bool createProcess)
{
    if (m_pending) {
        return;
    }
    const QString path = m_path->text().trimmed();
    if (!path.endsWith(".e", Qt::CaseInsensitive) || m_code->toPlainText().trimmed().isEmpty()) {
        m_feedback->setText("请填写 .e 程序路径和程序内容。");
        return;
    }
    m_submittedPath = path;
    m_pending = true;
    m_path->setEnabled(false);
    m_code->setReadOnly(true);
    m_priority->setEnabled(false);
    m_examples->setEnabled(false);
    m_save->setEnabled(false);
    m_create->setEnabled(false);
    m_feedback->setText("请求已发送，等待后端确认；尚未宣称保存或创建成功。");
    emit submitRequested(path, m_code->toPlainText(), m_priority->value(), createProcess);
}

void ProgramDialog::acknowledge(bool success, const QString &message)
{
    if (!m_pending) {
        return;
    }
    m_pending = false;
    if (success) {
        m_savedContent = m_code->toPlainText();
    }
    m_path->setEnabled(true);
    m_code->setReadOnly(false);
    m_priority->setEnabled(true);
    m_examples->setEnabled(true);
    m_save->setEnabled(true);
    m_create->setEnabled(true);
    m_feedback->setText(message);
}

void ProgramDialog::closeEvent(QCloseEvent *event)
{
    if (m_pending) {
        m_feedback->setText("请求尚未确认，请等待结果后关闭。");
        event->ignore();
        return;
    }
    if (m_code->toPlainText() != m_savedContent &&
        QMessageBox::question(this, "未保存程序", "放弃尚未保存的编辑内容？",
                              QMessageBox::Discard | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Discard) {
        event->ignore();
        return;
    }
    event->accept();
}

ResourceDialog::ResourceDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName("resourceDialog");
    setWindowTitle("资源配置 · 课程基线与扩展");
    resize(560, 540);
    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_preset = new QComboBox(this);
    m_preset->setObjectName("resourcePresetCombo");
    m_preset->addItems({"课程基线", "扩展配置"});
    auto spin = [this](const QString &name, int low, int high) {
        auto *value = new QSpinBox(this);
        value->setObjectName(name);
        value->setRange(low, high);
        return value;
    };
    m_memory = spin("memoryBytesInput", 64, 65536);
    m_memory->setSuffix(" B");
    m_pcbs = spin("pcbCapacityInput", 1, 256);
    m_quantum = spin("quantumInput", 1, 100);
    m_quantum->setSuffix(" tick");
    m_a = spin("devicesAInput", 1, 16);
    m_b = spin("devicesBInput", 1, 16);
    m_c = spin("devicesCInput", 1, 16);
    m_controllers = spin("controllersInput", 1, 16);
    m_compact = new QCheckBox("空闲总量足够但不连续时，允许自动拼接", this);
    m_compact->setObjectName("automaticCompactionInput");
    form->addRow("配置方案", m_preset);
    form->addRow("用户内存", m_memory);
    form->addRow("PCB 数量", m_pcbs);
    form->addRow("轮转时间片", m_quantum);
    form->addRow("A 类设备", m_a);
    form->addRow("B 类设备", m_b);
    form->addRow("C 类设备", m_c);
    form->addRow("通用控制器", m_controllers);
    form->addRow("分配算法", new QLabel("最优适应（Best Fit），回收合并相邻空闲区", this));
    root->addLayout(form);
    root->addWidget(m_compact);
    auto *hint = new QLabel("课程基线：512 B、10 PCB、5 tick、A/B/C=3/2/1、控制器=2。\n"
                           "磁盘保持 C/D 两盘、128×64 B、8 字节目录项。\n"
                           "资源变更只允许在后端支持且停止自动运行时申请；是否需要重置由后端确认。", this);
    hint->setWordWrap(true);
    root->addWidget(hint);
    m_feedback = new QLabel(this);
    m_feedback->setObjectName("resourceFeedback");
    m_feedback->setWordWrap(true);
    root->addWidget(m_feedback);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, this);
    m_apply = buttons->button(QDialogButtonBox::Apply);
    m_apply->setObjectName("applyResourcesButton");
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::hide);
    connect(m_preset, &QComboBox::currentIndexChanged, this, &ResourceDialog::selectPreset);
    connect(m_apply, &QPushButton::clicked, this, [this] {
        m_feedback->setText("配置请求已发送；界面容量仍以后端返回的状态为准。");
        emit configurationRequested({{"memoryBytes", m_memory->value()}, {"pcbCapacity", m_pcbs->value()},
            {"quantum", m_quantum->value()}, {"devicesA", m_a->value()}, {"devicesB", m_b->value()},
            {"devicesC", m_c->value()}, {"controllers", m_controllers->value()},
            {"allocationPolicy", "bestFit"}, {"automaticCompaction", m_compact->isChecked()}});
    });
    selectPreset(0);
}

void ResourceDialog::selectPreset(int index)
{
    if (index == 0) {
        m_memory->setValue(512);
        m_pcbs->setValue(10);
        m_quantum->setValue(5);
        m_a->setValue(3);
        m_b->setValue(2);
        m_c->setValue(1);
        m_controllers->setValue(2);
    }
    for (auto *spin : {m_memory, m_pcbs, m_quantum, m_a, m_b, m_c, m_controllers}) {
        spin->setEnabled(index != 0);
    }
}

void ResourceDialog::setState(const Frontend::Snapshot &state, bool preview)
{
    const auto &config = state.config;
    const bool baseline = state.memoryBytes == 512 && state.pcbCapacity == 10 && state.quantum == 5 &&
        config.devicesA == 3 && config.devicesB == 2 && config.devicesC == 1 && config.controllers == 2;
    m_preset->setCurrentIndex(baseline ? 0 : 1);
    m_memory->setValue(state.memoryBytes);
    m_pcbs->setValue(state.pcbCapacity);
    m_quantum->setValue(state.quantum);
    m_a->setValue(config.devicesA);
    m_b->setValue(config.devicesB);
    m_c->setValue(config.devicesC);
    m_controllers->setValue(config.controllers);
    m_compact->setChecked(config.automaticCompaction);
    m_apply->setEnabled(!preview && state.connected && !state.running && state.canConfigureResources);
    if (preview) {
        m_feedback->setText("当前为固定样例，可查看和编辑配置草案，不会改变样例资源。");
    } else if (!state.canConfigureResources || !state.connected) {
        m_feedback->setText("后端尚未提供资源配置能力，暂不能应用。");
    } else if (state.running) {
        m_feedback->setText("请先暂停自动运行，再申请资源变更。");
    } else {
        m_feedback->setText("可提交配置；后端确认后才生效，不自动清空现有进程。");
    }
}

void ResourceDialog::showResult(const QString &message)
{
    m_feedback->setText(message);
}
