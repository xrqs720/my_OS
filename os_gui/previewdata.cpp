#include "frontendstate.h"

namespace Frontend {

QString blockKindName(BlockKind kind)
{
    switch (kind) {
    case BlockKind::Free: return "空闲";
    case BlockKind::Fat: return "FAT";
    case BlockKind::Directory: return "目录";
    case BlockKind::File: return "文件数据";
    case BlockKind::Unknown: return "未提供";
    }
    return "未提供";
}

Snapshot disconnectedSnapshot()
{
    Snapshot s;
    for (const QString &name : {"C", "D"}) {
        Disk disk;
        disk.name = name;
        disk.blocks.resize(128);
        s.disks.append(disk);
    }
    return s;
}

// Five hand-authored UI fixtures, NOT a CPU or operating-system implementation.
Snapshot previewSnapshot(int frame)
{
    frame = qBound(0, frame, PreviewFrameCount - 1);
    Snapshot s;
    s.connected = true;
    s.tick = QVector<quint64>{12, 13, 14, 15, 18}.at(frame);
    s.quantumRemaining = frame < 2 ? 3 - frame : 4;
    Process a{"P01", "sum.e", "运行", "C:/bin/sum.e", 2 + qMin(frame, 1), 7 + qMin(frame, 1), 0, {}};
    Process b{"P02", "io.e", "就绪", "C:/bin/io.e", 0, 3, 0, {}};
    Process c{"P03", "sub.e", "阻塞", "D:/bin/sub.e", 1, 4, qMax(0, 2 - frame), "等待 A1"};
    s.current = a;
    s.ready = {b};
    s.blocked = {c};
    s.instruction = "x++;";
    s.psw = "正常";
    s.dr = a.value;
    s.instructionAddress = 8;
    s.instructionBytes = 4;
    s.pcbUsed = 3;
    s.memory = {{0, 80, "P01"}, {80, 64, "P02"}, {144, 64, "P03"}, {208, 304, {}}};
    if (frame >= 2) {
        b.state = "运行";
        c.state = "就绪";
        c.waitTicks = 0;
        c.waitReason.clear();
        s.current = b;
        s.ready = {c};
        s.blocked.clear();
        s.instruction = "x=3;";
        s.dr = 3;
        s.instructionAddress = 80;
        s.pcbUsed = 2;
        s.memory = {{0, 80, {}}, {80, 64, "P02"}, {144, 64, "P03"}, {208, 304, {}}};
        s.results = {{14, "P01", "C:/bin/sum.e", 8}};
    }
    if (frame == 3) {
        b.state = "阻塞"; b.pc = 1; b.waitTicks = 3; b.waitReason = "等待 B2";
        c.state = "运行"; c.pc = 2; c.value = 3;
        s.current = c;
        s.ready.clear();
        s.blocked = {b};
        s.instruction = "x--;";
        s.dr = 3;
        s.instructionAddress = 152;
    }
    if (frame == 4) {
        b.state = "运行"; b.pc = 2; b.value = 4;
        s.current = b;
        s.ready.clear(); s.blocked.clear();
        s.instruction = "x++;";
        s.instructionAddress = 88;
        s.dr = 4;
        s.pcbUsed = 1;
        s.memory = {{0, 80, {}}, {80, 64, "P02"}, {144, 368, {}}};
        s.results.append({18, "P03", "D:/bin/sub.e", 2});
    }
    for (const QString &name : {"A1", "A2", "A3", "B1", "B2", "C1", "控制器 1", "控制器 2"}) {
        Device d; d.name = name;
        if (frame < 2 && (name == "A1" || name == "控制器 1")) {
            d.owner = "P03"; d.remainingTicks = 2 - frame;
            d.controller = name == "A1" ? "控制器 1" : "A1";
        }
        if (frame == 3 && (name == "B2" || name == "控制器 2")) {
            d.owner = "P02"; d.remainingTicks = 3;
            d.controller = name == "B2" ? "控制器 2" : "B2";
        }
        s.devices.append(d);
    }
    for (const QString &name : {"C", "D"}) {
        Disk disk; disk.name = name; disk.blocks.resize(128);
        for (auto &block : disk.blocks) block.kind = BlockKind::Free;
        disk.blocks[0] = {BlockKind::Fat, "FAT[0–63]", -1};
        disk.blocks[1] = {BlockKind::Fat, "FAT[64–127]", -1};
        disk.blocks[2] = {BlockKind::Directory, name + ":/", -1};
        disk.blocks[3] = {BlockKind::Directory, name + ":/bin", -1};
        disk.blocks[4] = {BlockKind::Directory, name + ":/doc", -1};
        if (name == "C") {
            disk.blocks[8] = {BlockKind::File, "C:/bin/sum.e", -1};
            disk.blocks[9] = {BlockKind::File, "C:/bin/io.e", -1};
            disk.blocks[16] = {BlockKind::File, "C:/doc/msg", 17};
            disk.blocks[17] = {BlockKind::File, "C:/doc/msg", -1};
        } else {
            disk.blocks[12] = {BlockKind::File, "D:/bin/sub.e", -1};
        }
        s.disks.append(disk);
    }
    s.files = {
        {"C:/", {}, "C:/", true, 0, 2}, {"D:/", {}, "D:/", true, 0, 2},
        {"C:/bin", "C:/", "bin", true, 0, 3}, {"C:/doc", "C:/", "doc", true, 0, 4},
        {"D:/bin", "D:/", "bin", true, 0, 3}, {"D:/doc", "D:/", "doc", true, 0, 4},
        {"C:/bin/sum.e", "C:/bin", "sum.e", false, 17, 8},
        {"C:/bin/io.e", "C:/bin", "io.e", false, 17, 9},
        {"D:/bin/sub.e", "D:/bin", "sub.e", false, 13, 12},
        {"C:/doc/msg", "C:/doc", "msg", false, 65, 16, true, false}
    };
    for (auto &file : s.files)
        if (!file.directory) file.bytes = int(previewFileContent(file.path).toUtf8().size());
    s.openFiles = {{"C:/bin/io.e", "只读", "P02", 0}};
    // 以下大小仅用于说明系统区统计接口，不代表真实内核对象的 sizeof。
    s.systemAreas = {{"PCB 区（样例）", 640, s.pcbUsed * 64, "10 个样例槽位，展示空白链与占用情况"},
        {"主存分配表（样例）", 256, int(s.memory.size()) * 16, "最优适应，回收合并，可移动分区"},
        {"文件缓冲区（样例）", 128, 64, "64 B × 2 个缓冲区，与 512 B 用户区分开"}};
    auto enrich = [&s, frame](Process &p) {
        if (p.id.isEmpty()) {
            return;
        }
        p.priority = 50;
        p.executedTicks = 2 + frame;
        if (p.state == "就绪") {
            p.readyWaitTicks = 1 + frame;
        }
        for (const auto &region : s.memory) {
            if (region.owner == p.id) {
                p.memoryStart = region.start;
                p.memoryLength = region.length;
            }
        }
    };
    enrich(s.current);
    for (auto &p : s.ready) {
        enrich(p);
    }
    for (auto &p : s.blocked) {
        enrich(p);
    }
    for (int pcb = 1; pcb <= s.pcbCapacity; ++pcb) {
        const QString id = QString("P%1").arg(pcb, 2, 10, QChar('0'));
        bool used = s.current.id == id;
        for (const auto &p : s.ready) {
            used = used || p.id == id;
        }
        for (const auto &p : s.blocked) {
            used = used || p.id == id;
        }
        if (!used) {
            s.freePcbIds.append(QString("PCB%1").arg(pcb, 2, 10, QChar('0')));
        }
    }
    s.interrupts = {{s.tick, "PSW 检测（样例）", "每次解释 IR 前检测程序结束、I/O 完成和时间片中断"}};
    if (frame >= 2) {
        s.files.append({s.outputPath, "C:/", "out", false, 0, 18, true, false});
        s.disks[0].blocks[18] = {BlockKind::File, s.outputPath, -1};
        s.interrupts.append({14, "结束软中断（样例）", "P01 结束：写 out、回收内存与 PCB、重新调度"});
        s.interrupts.append({14, "I/O 中断（样例）", "A1 完成，唤醒 P03，并检查等待设备的队列"});
    }
    s.events = {{12, "调度", "样例：P01 获得 CPU，P02 在就绪队列等待。"},
                {12, "设备", "样例：P03 使用 A1，由控制器 1 服务。"}};
    if (frame >= 2) {
        s.events.append({14, "进程", "样例：P01 结束，最终 x = 8；写 out，回收 PCB 与主存。"});
        s.events.append({14, "设备", "样例：A1 完成，P03 从阻塞队列转入就绪队列。"});
        s.events.append({14, "调度", "样例：调度 P02，恢复它的 CPU 现场。"});
    }
    if (frame >= 3) s.events.append({15, "设备", "样例：P02 请求 B2 后阻塞，P03 获得 CPU。"});
    if (frame == 4) s.events.append({18, "进程", "样例：P03 结束，空闲分区合并。"});
    return s;
}

QString previewFileContent(const QString &path)
{
    if (path == "C:/bin/sum.e") return "x=6;\nx++;\nx++;\nend.;\n";
    if (path == "C:/bin/io.e") return "x=3;\n!B3;\nx++;\nend.;\n";
    if (path == "D:/bin/sub.e") return "x=5;\nx--;\nx--;\nx--;\nend.;\n";
    if (path == "C:/doc/msg") return "This is a read-only sample file for the simulated file system.\nHi!\n";
    return {};
}

} // namespace Frontend
