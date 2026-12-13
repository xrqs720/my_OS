#ifndef FRONTENDSTATE_H
#define FRONTENDSTATE_H

#include <QMetaType>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

// Display-only data contract. No scheduler, allocator, FAT or device logic lives here.
namespace Frontend {

struct Process {
    QString id, name, state, sourcePath;
    int pc = 0;
    int value = 0;
    int waitTicks = 0;
    QString waitReason;
    int priority = 50;
    quint64 readyWaitTicks = 0;
    quint64 executedTicks = 0;
    int memoryStart = -1;
    int memoryLength = 0;
};

struct MemoryRegion {
    int start = 0;
    int length = 0;
    QString owner; // Empty means free.
};

struct Device {
    QString name, owner, controller;
    int remainingTicks = 0;
    QStringList waiting;
};

enum class BlockKind { Unknown, Free, Fat, Directory, File };
struct DiskBlock {
    BlockKind kind = BlockKind::Unknown;
    QString owner;
    int next = -1; // -1: end/not applicable. Adapt your FAT sentinel in the backend adapter.
};
struct Disk {
    QString name;
    int blockBytes = 64;
    QVector<DiskBlock> blocks;
};

struct FileEntry {
    QString path, parentPath, name;
    bool directory = false;
    int bytes = 0;
    int firstBlock = -1;
    bool readOnly = false;
    bool hidden = false;
};
struct OpenFile {
    QString path, mode, owner;
    int position = 0;
};
struct Result {
    quint64 tick = 0;
    QString process, sourcePath;
    int value = 0;
};
struct Event {
    quint64 tick = 0;
    QString category, message;
};

// 这些是显示和配置请求的数据，不包含分配、调度等算法。
struct ResourceConfig {
    int memoryBytes = 512;
    int pcbCapacity = 10;
    int quantum = 5;
    int devicesA = 3;
    int devicesB = 2;
    int devicesC = 1;
    int controllers = 2;
    bool automaticCompaction = true;
};

struct SystemArea {
    QString name;
    int capacityBytes = 0;
    int usedBytes = 0;
    QString detail;
};

struct Snapshot {
    bool connected = false;
    bool running = false;
    quint64 tick = 0;
    int quantum = 5;
    int quantumRemaining = 0;
    int pcbCapacity = 10;
    int pcbUsed = 0;
    int memoryBytes = 512;
    Process current;
    QString instruction;
    QString psw;
    int dr = 0;
    int instructionAddress = -1;
    int instructionBytes = 1;
    QVector<Process> ready, blocked;
    QVector<MemoryRegion> memory;
    QVector<Device> devices; // Includes the two controllers.
    QVector<Disk> disks;
    QVector<FileEntry> files;
    QVector<OpenFile> openFiles;
    QVector<Result> results;
    QVector<Event> events;
    QString currentDirectory = "C:/";
    QVector<QString> freePcbIds;
    QVector<SystemArea> systemAreas;
    QVector<Event> interrupts;
    ResourceConfig config;
    bool canConfigureResources = false;
    bool canCompactMemory = false;
    QString allocationPolicy = "最优适应（Best Fit）";
    QString outputPath = "C:/out";
};

QString blockKindName(BlockKind kind);
Snapshot disconnectedSnapshot();
Snapshot previewSnapshot(int frame);
QString previewFileContent(const QString &path);
constexpr int PreviewFrameCount = 5;

} // namespace Frontend

Q_DECLARE_METATYPE(Frontend::Snapshot)
#endif
