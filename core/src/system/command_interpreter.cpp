
#include "system/command_interpreter.h"

namespace OS {

    Command_interpreter::Command_interpreter(Kernel& kernel) : kernel(kernel) {

    }

   
    std::vector<std::string> Command_interpreter::parse(const std::string& text){
        std::stringstream ss(text);
        std::vector<std::string> result;
        std::string temp;

        while(ss >> temp){
            result.push_back(temp);
        }

        return result;

    }

    
    Command_type Command_interpreter::get_command_type(const std::string& name){
        auto it = commands.find(name);

        if (it != commands.end()) {
            return commands[name];
        }

        // 判断是否为直接运行可执行文件的命令
        if(name.size() >= 2 && name.substr(name.size() - 2) == ".e") {
            return Command_type::run_file;
        }

        return Command_type::unknown;

    }

    
    Command_result Command_interpreter::handle_create(const std::string& path, bool overwrite){
        File_manager& fm = kernel.get_file_manager();
        std::string full = fm.absolute_path(path);

        Entry_position pos;

        // 文件已存在，且用户尚未确认覆盖。
        if (!overwrite && fm.locate_entry(full, pos)) {
            Directory_entry entry;
            if (!fm.read_entry(pos, entry))
                return {false, "读取目录项失败"};

            if (entry.attributes & Config::attr_directory)
                return {false, "存在同名目录"};

            if (entry.attributes & Config::attr_read_only)
                return {false, "只读文件不能覆盖"};

            if (fm.is_open(full))
                return {false, "文件正在使用"};

            return {false, "文件已存在，是否覆盖？",
                    Command_action::confirm_overwrite, full};
        }

        bool success = fm.create_file(full, overwrite);

        return {success, success ? "创建文件成功" : "创建文件失败"};

    }


    Command_result Command_interpreter::handle_edit(const std::string& path){
        File_manager& fm = kernel.get_file_manager();
        std::string full = fm.absolute_path(path);

        Entry_position pos;
        Directory_entry entry;

        if (!fm.locate_entry(full, pos))
            return {false, "文件不存在"};

        if (!fm.read_entry(pos, entry))
            return {false, "读取目录项失败"};

        if (entry.attributes & Config::attr_directory)
            return {false, "无法编辑目录"};

        return {true, "打开文件编辑器",
                Command_action::edit_file, full};

    }


    Command_result Command_interpreter::handle_change(const std::string& path, const std::string& attribute){
        File_manager& fm = kernel.get_file_manager();

        Entry_position pos;
        Directory_entry entry;

        if (!fm.locate_entry(path, pos) || !fm.read_entry(pos, entry))
            return {false, "文件不存在"};

        // 获取原来的两个属性。
        bool read_only = entry.attributes & Config::attr_read_only;
        bool hidden = entry.attributes & Config::attr_hidden;

        // 修改指定属性。
        if (attribute == "+r") read_only = true;
        else if (attribute == "-r") read_only = false;
        else if (attribute == "+h") hidden = true;
        else if (attribute == "-h") hidden = false;
        else return {false, "属性参数错误"};

        bool success = fm.change_attributes(path, read_only, hidden);

        return {success, success ? "属性修改成功" : "属性修改失败"};

    }


    Command_result Command_interpreter::execute(const std::string& command, int priority , bool overwrite){
        std::vector<std::string> args = parse(command);

        if (args.empty()) return {false, "命令不能为空"};

        Command_type type = get_command_type(args[0]);

        if (type == Command_type::unknown)
            return {false, "未知命令"};

        // 检查命令所需的参数数量。
        int count = 2;

        if (type == Command_type::copy ||
            type == Command_type::move ||
            type == Command_type::change) {
            count = 3;
        } else if (type == Command_type::run_file) {
            count = 1;
        }

        if (args.size() != count)
            return {false, "参数数量错误"};

        File_manager& fm = kernel.get_file_manager();
        bool success = false;

        switch (type) {
            case Command_type::create:
                return handle_create(args[1], overwrite);

            case Command_type::copy:
                success = fm.copy_file(args[1], args[2]);
                break;

            case Command_type::delete_:
                success = fm.delete_file(args[1]);
                break;

            case Command_type::move:
                success = fm.move_file(args[1], args[2]);
                break;

            case Command_type::type: {
                std::vector<char> data;

                if (!fm.read_file(args[1], data))
                    return {false, "读取文件失败"};

                return {true, std::string(data.begin(), data.end())};
            }

            case Command_type::edit:
                return handle_edit(args[1]);

            case Command_type::change:
                return handle_change(args[1], args[2]);

            case Command_type::format:
                if (args[1] != "C" && args[1] != "D" &&
                    args[1] != "C:" && args[1] != "D:")
                    return {false, "盘符错误"};

                success = fm.format(args[1][0]);
                break;

            case Command_type::makdir:
                success = fm.create_directory(args[1]);
                break;

            case Command_type::chadir:
                success = fm.change_directory(args[1]);
                break;

            case Command_type::rdir:
                success = fm.delete_directory(args[1], false);
                break;

            case Command_type::deldir:
                success = fm.delete_directory(args[1], true);
                break;

            case Command_type::run_file: {
                int pid = kernel.run_file(args[0], priority);

                if (pid == -1)
                    return {false, "创建进程失败"};

                return {true, "成功创建进程 P" + std::to_string(pid)};
            }

            case Command_type::unknown:
                return {false, "未知命令"};
        }

        return {success, success ? "命令执行成功" : "命令执行失败"};

    }

    
} // namespace name
