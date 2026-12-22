#pragma once

#include "system/kernel.h"
#include "system/command_interpreter.h"
#include "frontendstate.h"

#include <QObject>
#include <QTimer>
#include <QVariantMap>


class BackendAdapter : public QObject {
    Q_OBJECT

public:
    explicit BackendAdapter(QObject* parent = nullptr);

    bool init();

public slots:
    // 接收前端操作。
    void handleAction(const QString& action,
                      const QVariantMap& parameters);

signals:
    // 将结果发送给前端。
    void snapshotChanged(const Frontend::Snapshot& snapshot);

    void commandOutput(const QString& message, bool error);

    void fileContentReady(const QString& path,
                          const QString& content, bool readOnly);

    void fileSaveFinished(const QString& path,
                          bool success, const QString& message);

    void programCreationFinished(const QString& path,
                                 bool success, const QString& message);

    void configurationFinished(bool success, const QString& message);

private:
    OS::Kernel kernel;
    OS::Command_interpreter interpreter;

    QTimer timer;
    bool connected = false;

    // 时间推进。
    void advance();

    // 状态转换与发送。
    Frontend::Snapshot makeSnapshot();
    // 按资源类型将内核快照转换为前端的显示结构。
    Frontend::Process makeProcess(const OS::PCB& pcb,
                                  const OS::System_snapshot& snapshot);
    void collectProcesses(const OS::System_snapshot& snapshot,
                          Frontend::Snapshot& result);
    void collectDevices(const OS::System_snapshot& snapshot,
                        Frontend::Snapshot& result);
    void collectFiles(const OS::System_snapshot& snapshot,
                      Frontend::Snapshot& result);
    void publishSnapshot();

    // 命令及特殊文件操作。
    void executeCommand(const QVariantMap& parameters);
    void readFile(const QString& path);
    void saveFile(const QString& path, const QString& content);
    void createProgram(const QVariantMap& parameters);
};
