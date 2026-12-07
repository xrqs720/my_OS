#ifndef VISUALIZATIONWIDGETS_H
#define VISUALIZATIONWIDGETS_H

#include "frontendstate.h"
#include <QWidget>

QColor processColor(const QString &id);

class MemoryMapWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MemoryMapWidget(QWidget *parent = nullptr);
    void setState(int capacity, const QVector<Frontend::MemoryRegion> &regions,
                  int instructionAddress, int instructionBytes);
    QSize sizeHint() const override { return {400, 66}; }
signals:
    void regionActivated(int index);
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
private:
    int regionAt(const QPoint &position) const;
    int m_capacity = 512, m_instruction = -1, m_instructionBytes = 1;
    QVector<Frontend::MemoryRegion> m_regions;
};

class DiskMapWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DiskMapWidget(QWidget *parent = nullptr);
    void setDisk(const Frontend::Disk &disk);
    void setSelectedBlock(int index);
    QSize sizeHint() const override { return {430, 104}; }
signals:
    void blockActivated(int index);
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
private:
    QRectF blockRect(int index) const;
    int blockAt(const QPoint &position) const;
    Frontend::Disk m_disk;
    int m_selected = -1;
};
#endif
