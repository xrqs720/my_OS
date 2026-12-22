#include "fileeditordialog.h"
#include <QCloseEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QVBoxLayout>

namespace {
class InstructionHighlighter : public QSyntaxHighlighter
{
public:
    explicit InstructionHighlighter(QTextDocument *document) : QSyntaxHighlighter(document) {}
    void highlightBlock(const QString &text) override
    {
        auto highlight = [this, &text](const QString &pattern, const QColor &color, bool bold = false) {
            QTextCharFormat format; format.setForeground(color);
            if (bold) format.setFontWeight(QFont::DemiBold);
            auto matches = QRegularExpression(pattern).globalMatch(text);
            while (matches.hasNext()) {
                const auto match = matches.next();
                setFormat(match.capturedStart(), match.capturedLength(), format);
            }
        };
        highlight(R"(\bx\b)", QColor("#236ca4"), true);
        highlight(R"(\b[0-9]+\b)", QColor("#a7672f"));
        highlight(R"(![ABC][0-9];)", QColor("#8762b0"), true);
        highlight(R"(\b(gob;|end\.;))", QColor("#1a8c7b"), true);
    }
};
}

FileEditorDialog::FileEditorDialog(const QString &path, const QString &content, bool readOnly, QWidget *parent)
    : QDialog(parent), m_path(path), m_savedContent(content), m_readOnly(readOnly)
{
    setObjectName("fileEditorDialog"); setAttribute(Qt::WA_DeleteOnClose);
    resize(700, 530); setMinimumSize(500, 380);
    auto *root = new QVBoxLayout(this); root->setContentsMargins(20, 20, 20, 16); root->setSpacing(12);
    auto *title = new QLabel(path, this); title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    title->setStyleSheet("font-size: 16px; font-weight: 600; color: #244a6b;");
    root->addWidget(title);
    auto *hint = new QLabel(readOnly ? "只读文件 · 内容可以查看和复制" : "模拟文件编辑器 · 保存结果由当前数据来源确认", this);
    root->addWidget(hint);
    m_editor = new QPlainTextEdit(this); m_editor->setObjectName("fileContentEditor");
    m_editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_editor->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_editor->setTabStopDistance(m_editor->fontMetrics().horizontalAdvance(' ') * 4);
    m_editor->setPlainText(content); m_editor->setReadOnly(readOnly); root->addWidget(m_editor, 1);
    if (path.endsWith(".e", Qt::CaseInsensitive)) {
        new InstructionHighlighter(m_editor->document());
        root->addWidget(new QLabel("指令参考：x=?;   x++;   x--;   !A3;   gob;   end.;", this));
    }
    m_feedback = new QLabel(this); m_feedback->setWordWrap(true); root->addWidget(m_feedback);
    auto *row = new QHBoxLayout;
    m_info = new QLabel(this); row->addWidget(m_info, 1);
    m_revertButton = new QPushButton("还原", this); m_revertButton->setObjectName("revertFileButton");
    m_saveButton = new QPushButton("保存", this); m_saveButton->setObjectName("saveFileButton");
    m_runButton = new QPushButton("运行 .e", this); m_runButton->setObjectName("runEditorFileButton");
    auto *close = new QPushButton("关闭", this);
    row->addWidget(m_revertButton); row->addWidget(m_saveButton); row->addWidget(m_runButton); row->addWidget(close);
    root->addLayout(row);
    connect(m_editor, &QPlainTextEdit::textChanged, this, &FileEditorDialog::updateState);
    connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, &FileEditorDialog::updateState);
    connect(m_saveButton, &QPushButton::clicked, this, &FileEditorDialog::save);
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, &FileEditorDialog::save);
    connect(m_revertButton, &QPushButton::clicked, this, [this] { m_editor->setPlainText(m_savedContent); });
    connect(m_runButton, &QPushButton::clicked, this, [this] { emit runRequested(m_path); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    updateState();
}
bool FileEditorDialog::isDirty() const { return m_editor->toPlainText() != m_savedContent; }
void FileEditorDialog::updateState()
{
    const auto cursor = m_editor->textCursor();
    m_info->setText(QString("%1 B · %2 行 · 行 %3，列 %4")
        .arg(m_editor->toPlainText().toUtf8().size()).arg(m_editor->document()->blockCount())
        .arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1));
    m_saveButton->setEnabled(!m_readOnly && !m_pending && isDirty());
    m_revertButton->setEnabled(!m_readOnly && !m_pending && isDirty());
    m_runButton->setVisible(m_path.endsWith(".e", Qt::CaseInsensitive));
    m_runButton->setEnabled(!isDirty() && !m_pending);
    setWindowTitle((isDirty() ? "* " : "") + m_path + (m_readOnly ? " · 只读" : " · 文件编辑器"));
}
void FileEditorDialog::save()
{
    if (m_readOnly || m_pending || !isDirty()) return;
    m_pending = true; m_pendingContent = m_editor->toPlainText();
    m_editor->setReadOnly(true); m_feedback->setText("保存请求已发出，等待确认…"); updateState();
    emit saveRequested(m_path, m_pendingContent);
}
void FileEditorDialog::acknowledgeSave(bool success, const QString &message)
{
    if (!m_pending) return;
    if (success) m_savedContent = m_pendingContent;
    m_pendingContent.clear(); m_pending = false;
    m_editor->setReadOnly(m_readOnly); m_feedback->setText(message); updateState();
}
void FileEditorDialog::closeEvent(QCloseEvent *event)
{
    if (m_pending) {
        m_feedback->setText("保存尚未确认，请等待结果后关闭。"); event->ignore(); return;
    }
    if (isDirty() && QMessageBox::question(this, "未保存的修改", "放弃本次修改并关闭编辑器？",
        QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Discard) {
        event->ignore(); return;
    }
    event->accept();
    // 确认真正关闭编辑器后，通知文件管理器释放打开文件记录。
    emit fileClosed(m_path);
}
