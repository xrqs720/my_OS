#include "visualizationwidgets.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

QColor processColor(const QString &id)
{
    static const QVector<QColor> colors = {QColor("#4b82c3"), QColor("#2c9b90"),
        QColor("#8a73c1"), QColor("#bd8650"), QColor("#bd668a"), QColor("#6d95b1")};
    if (id.isEmpty()) return QColor("#e1eee8");
    uint hash = 0;
    for (QChar ch : id) hash = hash * 31 + ch.unicode();
    return colors.at(hash % colors.size());
}

MemoryMapWidget::MemoryMapWidget(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(66); setMouseTracking(true); setCursor(Qt::PointingHandCursor);
    setAccessibleName("主存分区图，点击分区查看详情");
}
void MemoryMapWidget::setState(int capacity, const QVector<Frontend::MemoryRegion> &regions,
                             int instructionAddress, int instructionBytes)
{
    m_capacity = qMax(1, capacity); m_regions = regions;
    m_instruction = instructionAddress; m_instructionBytes = qMax(1, instructionBytes); update();
}
void MemoryMapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    const QRectF bar(1, 5, width() - 2, qMax(20, height() - 29));
    p.setPen(QColor("#cfd9e3")); p.setBrush(QColor("#edf1f5")); p.drawRoundedRect(bar, 5, 5);
    for (const auto &region : m_regions) {
        const int start = qBound(0, region.start, m_capacity);
        const int end = qBound(start, region.start + qMax(0, region.length), m_capacity);
        QRectF rect(bar.x() + bar.width() * start / m_capacity, bar.y(),
                    bar.width() * (end - start) / m_capacity, bar.height());
        p.fillRect(rect.adjusted(1, 1, -1, -1), processColor(region.owner));
        const QString text = region.owner.isEmpty() ? QString("空闲 %1 B").arg(region.length) : region.owner;
        p.setPen(region.owner.isEmpty() ? QColor("#446e60") : Qt::white);
        if (p.fontMetrics().horizontalAdvance(text) + 8 < rect.width())
            p.drawText(rect, Qt::AlignCenter, text);
    }
    if (m_instruction >= 0 && m_instruction < m_capacity) {
        const double start = bar.x() + bar.width() * m_instruction / m_capacity;
        const double length = qMax(4.0, bar.width() * qMin(m_instructionBytes, m_capacity - m_instruction) / m_capacity);
        p.fillRect(QRectF(start, bar.y(), length, bar.height()), QColor("#e7a23e"));
    }
    p.setPen(QColor("#6f8094"));
    p.drawText(QRectF(0, bar.bottom() + 2, width() / 2, 22), Qt::AlignLeft | Qt::AlignVCenter, "0 B");
    p.drawText(QRectF(width() / 2, bar.bottom() + 2, width() / 2, 22), Qt::AlignRight | Qt::AlignVCenter,
               QString("%1 B").arg(m_capacity - 1));
}
int MemoryMapWidget::regionAt(const QPoint &position) const
{
    if (position.y() < 5 || position.y() > height() - 24 || width() < 3) return -1;
    const int address = qBound(0, int(double(position.x()) / width() * m_capacity), m_capacity - 1);
    for (int i = 0; i < m_regions.size(); ++i)
        if (address >= m_regions[i].start && address < m_regions[i].start + m_regions[i].length) return i;
    return -1;
}
void MemoryMapWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) { const int i = regionAt(e->position().toPoint()); if (i >= 0) emit regionActivated(i); }
}
void MemoryMapWidget::mouseMoveEvent(QMouseEvent *e)
{
    const int i = regionAt(e->position().toPoint());
    if (i < 0) { QToolTip::hideText(); return; }
    const auto &r = m_regions[i];
    QToolTip::showText(e->globalPosition().toPoint(), QString("地址 %1–%2 · %3 B\n%4\n点击查看分区表")
        .arg(r.start).arg(r.start + r.length - 1).arg(r.length).arg(r.owner.isEmpty() ? "空闲分区" : "占用进程：" + r.owner), this);
}

DiskMapWidget::DiskMapWidget(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(104); setMouseTracking(true); setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor); setAccessibleName("磁盘块图，点击或使用方向键选择块，回车查看详情");
}
void DiskMapWidget::setDisk(const Frontend::Disk &disk)
{
    m_disk = disk;
    if (m_selected >= disk.blocks.size()) m_selected = -1;
    update();
}
void DiskMapWidget::setSelectedBlock(int index)
{
    m_selected = index >= 0 && index < m_disk.blocks.size() ? index : -1; update();
}
QRectF DiskMapWidget::blockRect(int index) const
{
    const int rows = qMax(1, int((m_disk.blocks.size() + 15) / 16));
    const double cw = double(width()) / 16, ch = double(height()) / rows;
    return QRectF(index % 16 * cw + 1, index / 16 * ch + 1, qMax(1.0, cw - 3), qMax(1.0, ch - 3));
}
void DiskMapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    QFont f = font(); f.setPointSize(7); p.setFont(f);
    for (int i = 0; i < m_disk.blocks.size(); ++i) {
        const auto &b = m_disk.blocks[i];
        QColor color("#edf1f5");
        if (b.kind == Frontend::BlockKind::Free) color = QColor("#e1eee8");
        if (b.kind == Frontend::BlockKind::Fat) color = QColor("#d5deea");
        if (b.kind == Frontend::BlockKind::Directory) color = QColor("#f1e4c9");
        if (b.kind == Frontend::BlockKind::File) color = QColor("#b5d3ed");
        p.setPen(QPen(i == m_selected ? QColor("#1764a0") : color.darker(108), i == m_selected ? 2 : 0.6));
        p.setBrush(color); const auto rect = blockRect(i); p.drawRoundedRect(rect, 2, 2);
        p.setPen(QColor("#435b70"));
        if (rect.height() >= 10 && rect.width() >= 17) p.drawText(rect, Qt::AlignCenter, QString::number(i));
    }
}
int DiskMapWidget::blockAt(const QPoint &position) const
{
    if (!rect().contains(position) || width() == 0 || height() == 0) return -1;
    const int rows = qMax(1, int((m_disk.blocks.size() + 15) / 16));
    const int i = qMin(rows - 1, position.y() * rows / height()) * 16 + qMin(15, position.x() * 16 / width());
    return i < m_disk.blocks.size() ? i : -1;
}
void DiskMapWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) return;
    const int i = blockAt(e->position().toPoint());
    if (i >= 0) { setSelectedBlock(i); emit blockActivated(i); }
}
void DiskMapWidget::mouseMoveEvent(QMouseEvent *e)
{
    const int i = blockAt(e->position().toPoint());
    if (i < 0) { QToolTip::hideText(); return; }
    const auto &b = m_disk.blocks[i];
    QToolTip::showText(e->globalPosition().toPoint(), QString("%1 盘 · 块 %2 · %3\n%4\n点击查看 FAT 与块详情")
        .arg(m_disk.name).arg(i).arg(Frontend::blockKindName(b.kind), b.owner.isEmpty() ? "无占用文件" : b.owner), this);
}
void DiskMapWidget::keyPressEvent(QKeyEvent *e)
{
    if (m_disk.blocks.isEmpty()) return;
    int i = qMax(0, m_selected);
    if (e->key() == Qt::Key_Left) --i;
    else if (e->key() == Qt::Key_Right) ++i;
    else if (e->key() == Qt::Key_Up) i -= 16;
    else if (e->key() == Qt::Key_Down) i += 16;
    else if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) { emit blockActivated(i); return; }
    else { QWidget::keyPressEvent(e); return; }
    setSelectedBlock(qBound(0, i, int(m_disk.blocks.size()) - 1));
}
