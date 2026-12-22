#pragma once

#include "system/kernel.h"

#include <string>
#include <vector>
#include <sstream>
#include <unordered_map>

namespace OS {

    // 用户命令类型
    enum class Command_type {
        create,
        copy,
        delete_,
        move,
        type,
        edit,
        change,
        format,
        makdir,
        chadir,
        rdir,
        deldir,
        run_file,
        unknown
    };

    // 命令执行后需要前端处理的操作
    enum class Command_action {
        none,               // 普通命令
        edit_file,          // 打开文件编辑窗口
        confirm_overwrite   // 覆盖的确认框
    };

    // 命令执行结果
    struct Command_result {
        bool success = false;
        std::string message;                            // 提示信息
        Command_action action = Command_action::none;   // 前端进一步处理
        std::string path;
    };

    class Command_interpreter {
        public:

        Command_interpreter(Kernel& kernel);

        // 拆分命令和参数
        std::vector<std::string> parse(const std::string& text);

        // 识别命令类型
        Command_type get_command_type(const std::string& name);

        // 处理具有特殊逻辑的命令
        Command_result handle_create(const std::string& path, bool overwrite);
        Command_result handle_edit(const std::string& path);
        Command_result handle_change(const std::string& path, const std::string& attribute);

        // 统一执行入口
        Command_result execute(const std::string& command,
                               int priority = 50,
                               bool overwrite = false);

        private:

        Kernel& kernel;

        // 命令名称与命令类型的映射。
        std::unordered_map<std::string, Command_type> commands = {
            {"create", Command_type::create},   // 建文件
            {"copy", Command_type::copy},       // 复制
            {"delete", Command_type::delete_},  // 删文件
            {"move", Command_type::move},       // 移动
            {"type", Command_type::type},       // 读文件
            {"edit", Command_type::edit},       // 打开文件编辑器
            {"change", Command_type::change},   // 改文件属性
            {"format", Command_type::format},   // 格式化
            {"makdir", Command_type::makdir},   // 建目录
            {"chadir", Command_type::chadir},   // 切换当前目录
            {"rdir", Command_type::rdir},       // 删空目录
            {"deldir", Command_type::deldir}    // 递归删
        };

    };
    
} // namespace OS
