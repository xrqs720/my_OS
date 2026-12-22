
#include "backend_adapter.h"

#include <QApplication>
#include <QByteArray>
#include <QMessageBox>
#include <algorithm>

namespace {

// 将后端编号转换成前端统一使用的显示名称。
QString processId(int pid)
{
    return pid == -1 ? QString() : QString("P%1").arg(pid);
}

QString deviceName(const OS::Device& device)
{
    return QString(QChar(device.type)) + QString::number(device.id);
}

QString controllerName(const OS::Controller& controller)
{
    return QString("控制器 %1").arg(controller.id);
}

// FAT 中的 char 保存的是一个字节。将链尾 -1 转为前端约定的 -1，
// 其余字节转换成实际的磁盘块编号。
int blockNumber(char value)
{
    unsigned char number = static_cast<unsigned char>(value);
    return number == static_cast<unsigned char>(OS::Config::fat_end)
        ? -1 : number;
}

// Qt 对话框的文字使用 QString，后端文件内容则使用字节数组。
std::vector<char> fileBytes(const QString& content)
{
    QByteArray bytes = content.toUtf8();
    return std::vector<char>(bytes.begin(), bytes.end());
}

// 同名文件必须经用户确认才允许覆盖。
bool confirmOverwrite(const QString& path)
{
    return QMessageBox::question(
        QApplication::activeWindow(), "覆盖文件",
        path + "\n文件已经存在，是否覆盖？",
        QMessageBox::Yes | QMessageBox::Cancel,
        QMessageBox::Cancel) == QMessageBox::Yes;
}

} // namespace

BackendAdapter::BackendAdapter(QObject* parent)
    : QObject(parent), interpreter(kernel)
{
    // interpreter 引用上面创建的 kernel，因此解释命令和单步运行
    // 操作的是同一个模拟操作系统。
    // 定时器每次超时，Qt 都会自动调用 advance()。
    connect(&timer, &QTimer::timeout,
            this, &BackendAdapter::advance);
}

bool BackendAdapter::init()
{
    timer.stop();

    // Kernel 负责初始化各个管理器以及打开两块模拟磁盘。
    connected = kernel.init();
    publishSnapshot();

    if (!connected) {
        emit commandOutput("系统初始化失败，请检查模拟磁盘文件。", true);
    }
    return connected;
}

// 状态转换：将一个 PCB 的字段逐项复制到前端 Process。
Frontend::Process BackendAdapter::makeProcess(
    const OS::PCB& pcb, const OS::System_snapshot& snapshot)
{
    Frontend::Process process;
    process.id = processId(pcb.pid);
    process.name = QString::fromStdString(pcb.name);
    process.sourcePath = QString::fromStdString(pcb.source_path);
    process.pc = pcb.context.pc;
    process.value = pcb.context.dr;

    // 显示与后端调度算法一致的动态优先级。
    process.priority = pcb.priority + pcb.wait_time - pcb.executed_time;
    process.readyWaitTicks = pcb.wait_time;
    process.executedTicks = pcb.executed_time;
    process.memoryStart = pcb.memory_start;
    process.memoryLength = pcb.memory_size;

    switch (pcb.state) {
        case OS::Processstate::ready:
            process.state = "就绪";
            break;
        case OS::Processstate::running:
            process.state = "运行";
            break;
        case OS::Processstate::blocked:
            process.state = "阻塞";
            break;
    }

    if (pcb.state == OS::Processstate::blocked) {
        process.waitReason = "I/O";

        // 设备管理器知道进程具体处于哪条等待队列。
        // PCB 中的 io 状态统一表示由设备请求引起的阻塞。
        for (const auto& request : snapshot.waiting_device) {
            if (request.pid == pcb.pid) {
                process.waitReason = "等待 " +
                    QString(QChar(request.type)) + " 类设备";
                process.waitTicks = request.remaining_time;
            }
        }
        for (const auto& request : snapshot.waiting_controller) {
            if (request.pid == pcb.pid) {
                process.waitReason = "等待控制器";
                process.waitTicks = request.remaining_time;
            }
        }
        for (const auto& request : snapshot.active_requests) {
            if (request.pid == pcb.pid) {
                process.waitReason = "使用 " +
                    deviceName(snapshot.devices[request.device_index]);
                process.waitTicks = request.remaining_time;
            }
        }
    }
    return process;
}

void BackendAdapter::collectProcesses(
    const OS::System_snapshot& snapshot, Frontend::Snapshot& result)
{
    result.pcbCapacity = static_cast<int>(snapshot.pcb_table.size());
    result.pcbUsed = result.pcbCapacity -
        static_cast<int>(snapshot.free_slots.size());

    // 队列里面保存的是 PCB 下标，通过下标找到对应进程。
    if (snapshot.running_slot != -1) {
        result.current = makeProcess(
            snapshot.pcb_table[snapshot.running_slot], snapshot);
    }
    for (int slot : snapshot.ready_slots) {
        result.ready.append(makeProcess(snapshot.pcb_table[slot], snapshot));
    }
    for (int slot : snapshot.blocked_slots) {
        result.blocked.append(makeProcess(snapshot.pcb_table[slot], snapshot));
    }
    for (int slot : snapshot.free_slots) {
        result.freePcbIds.append(QString("PCB%1").arg(slot));
    }

    // 内存管理器维护空闲分区，PCB 保存已经分配的区域。
    // 将这两部分合在一起，前端就可以画出整块用户内存。
    for (const auto& partition : snapshot.free_partitions) {
        result.memory.append(Frontend::MemoryRegion{
            partition.start, partition.size, {}
        });
    }
    for (const auto& pcb : snapshot.pcb_table) {
        if (pcb.pid != -1) {
            result.memory.append(Frontend::MemoryRegion{
                pcb.memory_start, pcb.memory_size, processId(pcb.pid)
            });
        }
    }
    // 内存图按照真实地址从小到大排列。
    std::sort(result.memory.begin(), result.memory.end(),
              [](const Frontend::MemoryRegion& a,
                 const Frontend::MemoryRegion& b) {
                  return a.start < b.start;
              });
}

void BackendAdapter::collectDevices(
    const OS::System_snapshot& snapshot, Frontend::Snapshot& result)
{
    // 第一部分：实际的 A、B、C 类设备。
    for (int i = 0; i < static_cast<int>(snapshot.devices.size()); ++i) {
        const OS::Device& device = snapshot.devices[i];
        Frontend::Device display;
        display.name = deviceName(device);
        display.owner = processId(device.owner_pid);

        if (device.controller_index != -1) {
            display.controller =
                controllerName(snapshot.controllers[device.controller_index]);
        }

        // 根据设备下标获取剩余的 I/O 时间。
        for (const auto& request : snapshot.active_requests) {
            if (request.device_index == i) {
                display.remainingTicks = request.remaining_time;
            }
        }
        for (const auto& request : snapshot.waiting_controller) {
            if (request.device_index == i) {
                display.controller = "等待控制器";
                display.remainingTicks = request.remaining_time;
            }
        }

        // 等待设备的队列按类型维护，同类设备共享一条等待队列。
        for (const auto& request : snapshot.waiting_device) {
            if (request.type == device.type) {
                display.waiting.append(processId(request.pid));
            }
        }
        result.devices.append(display);
    }

    // 第二部分：通用控制器同样显示在前端设备表中。
    for (const auto& controller : snapshot.controllers) {
        Frontend::Device display;
        display.name = controllerName(controller);

        if (controller.device_index != -1) {
            const auto& device = snapshot.devices[controller.device_index];
            display.owner = processId(device.owner_pid);
            display.controller = deviceName(device);

            for (const auto& request : snapshot.active_requests) {
                if (request.device_index == controller.device_index) {
                    display.remainingTicks = request.remaining_time;
                }
            }
        }
        for (const auto& request : snapshot.waiting_controller) {
            display.waiting.append(processId(request.pid));
        }
        result.devices.append(display);
    }
}

void BackendAdapter::collectFiles(
    const OS::System_snapshot& snapshot, Frontend::Snapshot& result)
{
    // 先根据两个磁盘的 FAT 表，建立磁盘块显示数据。
    for (int i = 0; i < 2; ++i) {
        Frontend::Disk disk;
        disk.name = QString(QChar('C' + i));
        disk.blockBytes = OS::Config::disk_size;

        const auto& fat = snapshot.fat_tables[i];
        disk.blocks.resize(static_cast<int>(fat.size()));
        for (int block = 0; block < disk.blocks.size(); ++block) {
            auto& display = disk.blocks[block];
            if (block < OS::Config::fat_count) {
                display.kind = Frontend::BlockKind::Fat;
                display.owner = "FAT";
            } else if (fat[block] == OS::Config::fat_free) {
                display.kind = Frontend::BlockKind::Free;
            } else {
                // 已经分配但尚未确定属于文件还是目录。
                display.kind = Frontend::BlockKind::Unknown;
                display.next = blockNumber(fat[block]);
            }
        }
        result.disks.append(disk);
    }

    // 再遍历内核收集的全部文件和目录，补充目录树与盘块归属。
    for (const auto& state : snapshot.files) {
        const OS::Directory_entry& entry = state.entry;
        Frontend::FileEntry file;
        file.path = QString::fromStdString(state.path);

        if (state.path.size() == 3) {
            // C:/ 或 D:/ 是根目录，没有父目录。
            file.name = file.path;
        } else {
            int slash = file.path.lastIndexOf('/');
            file.name = file.path.mid(slash + 1);
            file.parentPath = file.path.left(slash);
            if (file.parentPath.endsWith(':')) file.parentPath += '/';
        }

        file.directory = entry.attributes & OS::Config::attr_directory;
        file.readOnly = entry.attributes & OS::Config::attr_read_only;
        file.hidden = entry.attributes & OS::Config::attr_hidden;
        file.bytes = entry.file_size;
        file.firstBlock = blockNumber(entry.first_block);
        result.files.append(file);

        // 沿 FAT 链依次标记该文件或目录占用的全部磁盘块。
        // 空文件的起始块为 -1，不会进入循环。
        Frontend::Disk& disk = result.disks[state.path[0] - 'C'];
        int block = file.firstBlock;
        for (int count = 0;
             block >= OS::Config::disk_root && block < disk.blocks.size()
                 && count < disk.blocks.size();
             ++count) {
            auto& display = disk.blocks[block];
            display.kind = file.directory
                ? Frontend::BlockKind::Directory : Frontend::BlockKind::File;
            display.owner = file.path;
            block = display.next;
        }
    }

    for (const auto& file : snapshot.open_files) {
        result.openFiles.append(Frontend::OpenFile{
            QString::fromStdString(file.path),
            QString::fromStdString(file.mode),
            QString::fromStdString(file.owner),
            file.position
        });
    }
    result.currentDirectory = QString::fromStdString(snapshot.current_directory);
}

Frontend::Snapshot BackendAdapter::makeSnapshot()
{
    Frontend::Snapshot result;
    result.connected = connected;
    if (!connected) return result;

    // 一次性从内核取得当前状态，以下操作仅整理展示数据。
    OS::System_snapshot snapshot = kernel.get_snapshot();

    // CPU、时钟和时间片。
    result.running = timer.isActive();
    result.tick = snapshot.tick;
    result.quantum = snapshot.time_slice;
    result.quantumRemaining = snapshot.remaining_slice;
    result.instruction = QString::fromStdString(snapshot.last_instruction);
    result.dr = snapshot.registers.dr;
    result.psw = QString::number(snapshot.registers.psw, 2)
        .rightJustified(4, '0');
    result.memoryBytes = snapshot.memory_size;

    // 队列、内存分区、设备、FAT、目录树及打开文件表。
    collectProcesses(snapshot, result);
    collectDevices(snapshot, result);
    collectFiles(snapshot, result);

    // 只高亮仍属于当前运行进程的有效指令地址。
    if (snapshot.running_slot != -1 &&
        snapshot.instruction_address >= result.current.memoryStart &&
        snapshot.instruction_address + snapshot.instruction_bytes <=
            result.current.memoryStart + result.current.memoryLength) {
        result.instructionAddress = snapshot.instruction_address;
        result.instructionBytes = snapshot.instruction_bytes;
    }

    // 转换执行结果及系统事件，其中中断事件也提供给时钟详情窗口。
    for (const auto& record : snapshot.results) {
        result.results.append(Frontend::Result{
            static_cast<quint64>(record.tick), processId(record.pid),
            QString::fromStdString(record.source_path), record.value
        });
    }
    for (const auto& event : snapshot.events) {
        Frontend::Event display{
            static_cast<quint64>(event.tick),
            QString::fromStdString(event.category),
            QString::fromStdString(event.message)
        };
        result.events.append(display);
        if (event.category == "中断") result.interrupts.append(display);
    }

    // 资源配置来自后端当前固定的 Config。
    result.config.memoryBytes = result.memoryBytes;
    result.config.pcbCapacity = result.pcbCapacity;
    result.config.quantum = result.quantum;
    result.config.devicesA = OS::Config::device_a_count;
    result.config.devicesB = OS::Config::device_b_count;
    result.config.devicesC = OS::Config::device_c_count;
    result.config.controllers = OS::Config::controller_count;
    result.config.automaticCompaction = true;
    result.canCompactMemory = true;
    result.canConfigureResources = false;

    // PCB 表有固定槽位。空闲分区表和打开文件表是动态容器，
    // 这里只统计当前记录所占的 C++ 对象大小（不含动态字符串空间）。
    int pcbBytes = static_cast<int>(sizeof(OS::PCB));
    int partitionBytes = static_cast<int>(
        snapshot.free_partitions.size() * sizeof(OS::MemoryPartition));
    int openFileBytes = static_cast<int>(
        snapshot.open_files.size() * sizeof(OS::Open_file));
    result.systemAreas = {
        {"PCB 区", result.pcbCapacity * pcbBytes,
            result.pcbUsed * pcbBytes, "固定 PCB 槽位；不含动态字符串空间"},
        {"空闲分区表", partitionBytes, partitionBytes,
            "动态表，按当前分区记录统计"},
        {"打开文件表", openFileBytes, openFileBytes,
            "动态表，按当前记录统计；不含动态字符串空间"},
        {"FAT 表", 2 * OS::Config::disk_count, 2 * OS::Config::disk_count,
            "两个磁盘的 FAT 字节数组"},
        {"文件读写缓冲区", 0, 0, "磁盘读写使用临时缓冲区"}
    };

    return result;
}

void BackendAdapter::publishSnapshot()
{
    // emit 发出信号，main.cpp 中的 connect 会将其交给前端。
    Frontend::Snapshot snapshot = makeSnapshot();
    emit snapshotChanged(snapshot);
}

void BackendAdapter::advance()
{
    // 每次只推进一个模拟节拍，然后刷新界面。
    kernel.step();
    publishSnapshot();
}

void BackendAdapter::handleAction(
    const QString& action, const QVariantMap& parameters)
{
    // refresh 也允许在初始化失败时重新尝试连接。
    if (action == "refresh" && !connected) {
        init();
        return;
    }
    if (!connected) {
        emit commandOutput("后端未连接。", true);
        return;
    }

    // 前端使用 QVariantMap 携带参数，通过键名读取相应的值。
    QString path = parameters.value("path").toString();
    int priority = parameters.value("priority", 50).toInt();
    OS::File_manager& fm = kernel.get_file_manager();

    // 一、运行控制。
    if (action == "start") {
        timer.start(qMax(1, parameters.value("intervalMs", 500).toInt()));
    } else if (action == "pause") {
        timer.stop();
    } else if (action == "step") {
        advance();
        return; // advance() 已发送快照。
    } else if (action == "reset") {
        timer.stop();
        // Kernel::reset 只重置运行资源，磁盘中的文件继续保留。
        kernel.reset();
    } else if (action == "setTickInterval") {
        timer.setInterval(qMax(1, parameters.value("milliseconds", 500).toInt()));
    } else if (action == "refresh") {
        // 直接执行函数末尾的 publishSnapshot() 即可。
    }

    // 二、命令、程序创建与文件编辑。
    else if (action == "executeCommand") {
        executeCommand(parameters);
    } else if (action == "runFile") {
        int pid = kernel.run_file(path.toStdString(), priority);
        emit commandOutput(pid == -1 ? "创建进程失败"
            : "成功创建进程 " + processId(pid), pid == -1);
    } else if (action == "readFile") {
        readFile(path);
    } else if (action == "saveFile") {
        saveFile(path, parameters.value("content").toString());
    } else if (action == "closeFile") {
        fm.close_file(path.toStdString());
    } else if (action == "createProgram") {
        createProgram(parameters);
    }

    // 三、从目录树和文件菜单发出的请求。
    else if (action == "createFile") {
        OS::Command_result result = interpreter.handle_create(path.toStdString(), false);
        if (result.action == OS::Command_action::confirm_overwrite) {
            if (confirmOverwrite(QString::fromStdString(result.path))) {
                result = interpreter.handle_create(result.path, true);
            } else {
                result = {false, "已取消覆盖"};
            }
        }
        emit commandOutput(QString::fromStdString(result.message), !result.success);
    } else if (action == "createDirectory") {
        bool success = fm.create_directory(path.toStdString());
        emit commandOutput(success ? "目录创建成功" : "目录创建失败", !success);
    } else if (action == "changeDirectory") {
        bool success = fm.change_directory(path.toStdString());
        emit commandOutput(success ? "目录切换成功" : "目录切换失败", !success);
    } else if (action == "copyEntry" || action == "moveEntry") {
        std::string source = parameters.value("source").toString().toStdString();
        std::string destination = parameters.value("destination").toString().toStdString();
        bool success = action == "copyEntry"
            ? fm.copy_file(source, destination)
            : fm.move_file(source, destination);
        emit commandOutput(success ? "操作成功" : "操作失败", !success);
    } else if (action == "deleteEntry") {
        OS::Entry_position pos;
        OS::Directory_entry entry;
        std::string target = path.toStdString();
        bool success = false;
        if (fm.locate_entry(target, pos) && fm.read_entry(pos, entry)) {
            if (entry.attributes & OS::Config::attr_directory) {
                success = fm.delete_directory(
                    target, parameters.value("recursive").toBool());
            } else {
                success = fm.delete_file(target);
            }
        }
        emit commandOutput(success ? "删除成功" : "删除失败", !success);
    } else if (action == "changeAttributes") {
        bool success = fm.change_attributes(
            path.toStdString(), parameters.value("readOnly").toBool(),
            parameters.value("hidden").toBool());
        emit commandOutput(success ? "属性修改成功" : "属性修改失败", !success);
    } else if (action == "formatDisk") {
        QString disk = parameters.value("disk").toString();
        bool success = (disk == "C" || disk == "D") &&
            fm.format(disk.at(0).toLatin1());
        emit commandOutput(success ? "格式化成功" : "格式化失败", !success);
    }

    // 四、资源管理操作。
    else if (action == "compactMemory") {
        kernel.compact_memory();
        emit commandOutput("内存拼接完成", false);
    } else if (action == "configureResources") {
        // 当前内核使用编译期常量，前端应显示实际支持的固定资源。
        emit configurationFinished(false, "当前使用固定资源配置，请在 Config 中修改。");
    } else {
        emit commandOutput("未知操作：" + action, true);
        return;
    }

    // 普通操作完成后统一刷新状态，包括执行失败时的真实状态。
    publishSnapshot();
}

void BackendAdapter::executeCommand(const QVariantMap& parameters)
{
    // Qt 的 QString 转换为后端 Command_interpreter 所需的 std::string。
    std::string command = parameters.value("command").toString().toStdString();
    int priority = parameters.value("priority", 50).toInt();
    OS::Command_result result = interpreter.execute(command, priority);

    // 命令解释器遇到同名文件时会要求用户确认。
    // 用户同意后，再带着 overwrite = true 重新执行原命令。
    if (result.action == OS::Command_action::confirm_overwrite) {
        if (confirmOverwrite(QString::fromStdString(result.path))) {
            result = interpreter.execute(command, priority, true);
        } else {
            emit commandOutput("已取消覆盖", false);
            return;
        }
    }

    // edit 命令需要返回实际文件内容，打开编辑窗口。
    if (result.action == OS::Command_action::edit_file) {
        readFile(QString::fromStdString(result.path));
        return;
    }
    emit commandOutput(QString::fromStdString(result.message), !result.success);
}

void BackendAdapter::readFile(const QString& path)
{
    OS::File_manager& fm = kernel.get_file_manager();
    std::string full = fm.absolute_path(path.toStdString());
    OS::Entry_position pos;
    OS::Directory_entry entry;
    std::vector<char> data;

    // 查找文件及其属性，再读取整个文件内容。
    if (!fm.locate_entry(full, pos) || !fm.read_entry(pos, entry) ||
        !fm.read_file(full, data)) {
        emit commandOutput("读取文件失败：" + path, true);
        return;
    }

    bool readOnly = entry.attributes & OS::Config::attr_read_only;

    // 记录文件已打开。编辑器关闭时，closeFile 请求会移除这条记录。
    if (!fm.is_open(full) && !fm.open_file(full, readOnly ? "r" : "rw", "用户")) {
        emit commandOutput("打开文件失败：" + path, true);
        return;
    }

    // 将字节数组按照 UTF-8 转成 Qt 字符串，传递给文件编辑器。
    QString content = QString::fromUtf8(data.data(), data.size());
    emit fileContentReady(QString::fromStdString(full), content, readOnly);
}

void BackendAdapter::saveFile(const QString& path, const QString& content)
{
    OS::File_manager& fm = kernel.get_file_manager();
    std::string full = fm.absolute_path(path.toStdString());

    // 编辑器保存时需要存在对应的打开文件记录。
    // write_file 会检查属性，并负责分配盘块和更新 FAT。
    bool success = fm.is_open(full) && fm.write_file(full, fileBytes(content));

    // 无论成功或失败，都通知编辑器，否则保存按钮会一直等待。
    emit fileSaveFinished(path, success,
        success ? "文件保存成功" : "文件保存失败，请检查文件状态或磁盘空间");
}

void BackendAdapter::createProgram(const QVariantMap& parameters)
{
    QString path = parameters.value("path").toString();
    QString content = parameters.value("content").toString();
    int priority = parameters.value("priority", 50).toInt();
    bool createProcess = parameters.value("createProcess").toBool();

    OS::File_manager& fm = kernel.get_file_manager();
    std::string full = fm.absolute_path(path.toStdString());

    // 本项目中的可执行文件扩展名为小写 e。
    if (!path.endsWith(".e") || content.trimmed().isEmpty()) {
        emit programCreationFinished(path, false, "请填写 .e 文件路径及程序内容");
        return;
    }

    OS::Entry_position pos;
    bool exists = fm.locate_entry(full, pos);
    if (exists) {
        OS::Directory_entry entry;
        if (!fm.read_entry(pos, entry) ||
            (entry.attributes & (OS::Config::attr_directory | OS::Config::attr_read_only)) ||
            fm.is_open(full)) {
            emit programCreationFinished(path, false, "同名文件当前无法覆盖");
            return;
        }

        // 前端已确认覆盖时携带 overwrite；相对路径的同名情况由这里确认。
        if (!parameters.value("overwrite").toBool() &&
            !confirmOverwrite(QString::fromStdString(full))) {
            emit programCreationFinished(path, false, "已取消覆盖");
            return;
        }
    } else if (!fm.create_file(full)) {
        emit programCreationFinished(path, false, "创建程序文件失败");
        return;
    }

    // 对已有文件直接写入，利用 write_file 原有的失败恢复机制。
    // 新文件若写入失败，则回收刚创建的空目录项。
    if (!fm.write_file(full, fileBytes(content))) {
        if (!exists) fm.delete_file(full);
        emit programCreationFinished(path, false, "程序保存失败");
        return;
    }

    // 保存成功后，才根据用户选择加载程序、创建进程。
    if (createProcess) {
        int pid = kernel.run_file(full, priority);
        if (pid == -1) {
            emit programCreationFinished(path, false, "程序已保存，但创建进程失败");
            return;
        }
        emit programCreationFinished(path, true,
            "程序已保存，成功创建进程 " + processId(pid));
    } else {
        emit programCreationFinished(path, true, "程序已保存");
    }
}
