
#include "filesystem/file_manager.h"

#include <cstring>

namespace OS {

    bool File_manager::format(char drive){
        if (drive != 'C' && drive != 'D') return false;
        // 根据盘符选择磁盘。
        Drive& cur = drives[drive - 'C'];

        // 重置FAT表。
        cur.fat.reset();

        // 清空根目录和数据区。
        std::vector<char> data(Config::disk_size, 0);
        for (int i = Config::disk_root; i < Config::disk_count; i++) {
            if (!cur.disk.write(i, data)) return false;
        }

        // 移除该磁盘中的打开文件记录。
        for (auto it = open_files.begin(); it != open_files.end();) {
            if (it->path[0] == drive) {
                it = open_files.erase(it);
            } else {
                ++it;
            }
        }

        // 如果格式化的是当前磁盘，返回根目录。
        if (!cur_address.empty() && cur_address[0] == drive) {
            cur_address = std::string(1, drive) + ":/";
        }

        // 将新的FAT表写入磁盘。
        return cur.fat.save(cur.disk);
    }
    
    bool File_manager::init(){
        for (int i = 0; i < 2; i++) {
            // 生成磁盘文件名：disk1、disk2。
            std::string path = "disk" + std::to_string(i + 1);

            // 记录磁盘文件原来是否存在。
            bool exists = std::filesystem::exists(path);

            Drive& cur = drives[i];

            // 打开磁盘，不存在时 Disk::open会自动创建。
            if (!cur.disk.open(path)) return false;

            if (exists) {
                // 已有磁盘，加载原来的FAT表。
                if (!cur.fat.load(cur.disk)) return false;
            } else {
                // 新磁盘，进行格式化。
                if (!format('C' + i)) return false;
            }
        }

        open_files.clear();
        // 系统启动后默认位于C盘根目录。
        cur_address = "C:/";

        return true;
    }


    bool File_manager::read_entry(const Entry_position& pos, Directory_entry& entry){
        // 找到目录项位置
        Drive& cur = drives[pos.drive - 'C'];
        std::vector<char> data = cur.disk.read_block(pos.block);
        if (data.empty()) return false;

        // 存入entry
        int offset = pos.index * sizeof(Directory_entry);
        std::memcpy(&entry, data.data() + offset, sizeof(Directory_entry));

        return true;
    }


    bool File_manager::write_entry(const Entry_position& pos, const Directory_entry& entry) {
        // 找到目录项位置
        Drive& cur = drives[pos.drive - 'C'];
        std::vector<char> data = cur.disk.read_block(pos.block);
        if (data.empty()) return false;

        // entry存入
        int offset = pos.index * sizeof(Directory_entry);
        std::memcpy(data.data() + offset, &entry, sizeof(Directory_entry));

        return cur.disk.write(pos.block, data);
    }


    bool File_manager::find_entry(char drive, int dir_start,
                        const std::string& name, Entry_position& pos){
        //代码
        Drive& cur = drives[drive - 'C'];

        std::vector<int> chain = cur.fat.get_chain(dir_start);
        int count = Config::disk_size / sizeof(Directory_entry);

        for(auto block : chain){
            std::vector<char> data = cur.disk.read_block(block);
            if (data.empty()) return false;

            for(int i = 0; i < count; i++){
                Directory_entry entry;

                // 从磁盘块数据中取出当前目录项。
                int offset = i * sizeof(Directory_entry);
                std::memcpy(&entry, data.data() + offset, sizeof(Directory_entry));

                if (entry.name[0] == '\0') continue;

                // 拼接文件名。
                std::string full_name;
                for (int j = 0; j < 3 && entry.name[j] != '\0'; j++) {
                    full_name += entry.name[j];
                }

                // 拼接扩展名。
                if (entry.extension != '\0') {
                    full_name += '.';
                    full_name += entry.extension;
                }

                // 找到目标，保存目录项位置。
                if (full_name == name) {
                    pos = {drive, block, i};
                    return true;
                }
            }
        }
        return false;

    }



    bool File_manager::find_free_entry(char drive, int dir_start, Entry_position& pos){
        Drive& cur = drives[drive - 'C'];

        std::vector<int> chain = cur.fat.get_chain(dir_start);
        int count = Config::disk_size / sizeof(Directory_entry);

        for(auto block : chain){
            std::vector<char> data = cur.disk.read_block(block);
            if (data.empty()) return false;

            for(int i = 0; i < count; i++){
                Directory_entry entry;

                int offset = i * sizeof(Directory_entry);
                std::memcpy(&entry, data.data() + offset, sizeof(Directory_entry));

                // 本磁盘块找到了空闲的
                if (entry.name[0] == '\0') {
                    pos = {drive, block, i};
                    return true;
                }
            }
        }

        if (dir_start == Config::disk_root) return false;
        
        // 需要扩容
        int old_count = chain.size();
        if (!cur.fat.resize(dir_start, old_count + 1)) return false;

        chain = cur.fat.get_chain(dir_start);
        int cur_block = chain.back();
        std::vector<char> data(Config::disk_size, 0);

        if (!cur.disk.write(cur_block, data) || !cur.fat.save(cur.disk)) {
            // 写入失败，撤销本次扩容。
            cur.fat.resize(dir_start, old_count);
            cur.fat.save(cur.disk);
            return false;
        }

        // 找到的结果
        pos = {drive, cur_block, 0};

        return true;

    }


    
    std::string File_manager::absolute_path(const std::string& path){
        if(path.empty()) return path;

        std::string full = path;

        if(path.size() < 2 || path[1] != ':'){
            full = cur_address + "/" + path;
        }

        if (full.size() < 3 ||
            (full[0] != 'C' && full[0] != 'D') ||
            full[1] != ':' || full[2] != '/') {
            return "";
        }

        std::stringstream ss(full.substr(3));
        std::vector<std::string> parts;
        std::string part;

        while(std::getline(ss, part, '/')){
            if (part.empty() || part == ".") continue;

            if (part == "..") {
                if (!parts.empty()) parts.pop_back();
            } else {
                parts.push_back(part);
            }
        }

        // 重新拼接完整路径
        std::string result = full.substr(0, 3);

        for (const auto& part : parts) {
            if (result.back() != '/') result += '/';
            result += part;
        }

        return result;

    }


    bool File_manager::locate_directory(const std::string& path, char& drive, int& start){
        std::string full = absolute_path(path);
        if (full.empty()) return false;

        drive = full[0];

        start = Config::disk_root;
        std::stringstream ss(full.substr(3));
        std::string name;

        while (std::getline(ss, name, '/')) {
            Entry_position pos;
            Directory_entry entry;

            // 在当前目录中查找下一级目录。
            if (!find_entry(drive, start, name, pos)) return false;
            if (!read_entry(pos, entry)) return false;

            // 判断是否具有目录属性。
            if (!(entry.attributes & Config::attr_directory)) return false;

            start = entry.first_block;
        }

        return true;
    }

    
    bool File_manager::locate_entry(const std::string& path, Entry_position& pos){
        std::string full = absolute_path(path);

        // 根目录没有对应的目录项。
        if (full.size() <= 3) return false;

        // 找到最后一个斜杠的位置。
        int index = full.find_last_of('/');

        std::string parent = full.substr(0, index + 1);
        std::string name = full.substr(index + 1);

        char drive;
        int start;

        // 定位父目录。
        if (!locate_directory(parent, drive, start)) return false;

        // 在父目录中查找目标目录项
        return find_entry(drive, start, name, pos);

    }


    bool File_manager::set_file_name(Directory_entry& entry,
                                  const std::string& name) {
        auto dot = name.find('.');
        std::string base = name.substr(0, dot);

        if (base.empty() || base.size() > 3) return false;
        if (dot != std::string::npos && name.size() != dot + 2) return false;

        std::memset(entry.name, 0, sizeof(entry.name));
        std::memcpy(entry.name, base.data(), base.size());

        entry.extension = dot == std::string::npos ? 0 : name[dot + 1];

        return true;
    }



    bool File_manager::create_file(const std::string& path, bool overwrite ){
        std::string full = absolute_path(path);
        if (full.size() <= 3) return false;

        int index = full.find_last_of('/');
        std::string parent = full.substr(0, index + 1);
        std::string name = full.substr(index + 1);

        Directory_entry entry;
        auto dot = name.find('.');
        std::string base_name = name.substr(0, dot);

        if (base_name.empty() || base_name.size() > 3) return false;

        std::memcpy(entry.name, base_name.data(), base_name.size());

        if (dot != std::string::npos) {
            if (name.size() != dot + 2) return false;
            entry.extension = name[dot + 1];
        }

        // 定位父目录
        char drive;
        int start;
        if (!locate_directory(parent, drive, start)) return false;

        Entry_position pos;

        // 判断是否存在同名文件
        if (find_entry(drive, start, name, pos)) {
            if (!overwrite) return false;
            if (is_open(full)) return false;

            Directory_entry old_entry;
            if (!read_entry(pos, old_entry)) return false;

            // 目录和只读文件不能覆盖
            if (old_entry.attributes & Config::attr_directory) return false;
            if (old_entry.attributes & Config::attr_read_only) return false;

            Drive& cur = drives[drive - 'C'];
            Fat_table old_fat = cur.fat;

            // 将目录项更新为空文件
            entry.attributes = old_entry.attributes;
            if (!write_entry(pos, entry)) return false;

            cur.fat.release(old_entry.first_block);
            if (cur.fat.save(cur.disk)) return true;

            // 保存失败，恢复原来的记录。
            cur.fat = old_fat;
            cur.fat.save(cur.disk);
            write_entry(pos, old_entry);
            return false;
        }

        // 寻找空闲目录项。
        if (!find_free_entry(drive, start, pos)) return false;

        // 将新文件的目录项写入磁盘。
        return write_entry(pos, entry);

    }


    bool File_manager::create_directory(const std::string& path){
        std::string full = absolute_path(path);
        if (full.size() <= 3) return false;

        int index = full.find_last_of('/');
        std::string parent = full.substr(0, index + 1);
        std::string name = full.substr(index + 1);

        // 目录名称最多3字节且没有扩展名
        if (name.empty() || name.size() > 3) return false;
        if (name.find('.') != std::string::npos) return false;

        // 定位父目录
        char drive;
        int start;
        if (!locate_directory(parent, drive, start)) return false;

        Entry_position pos;

        // 存在同名目录
        if (find_entry(drive, start, name, pos)) return false;

        // 寻找空闲目录项。
        if (!find_free_entry(drive, start, pos)) return false;

        // 申请磁盘块
        Drive& cur = drives[drive - 'C'];
        int block = cur.fat.request(1);
        if (block == -1) return false;

        // 填写目录项
        Directory_entry entry;
        std::memcpy(entry.name, name.data(), name.size());
        entry.attributes = Config::attr_directory;
        entry.first_block = block;

        // 初始化空数据块
        std::vector<char> data(Config::disk_size, 0);

        if (!cur.disk.write(block, data) ||
            !cur.fat.save(cur.disk) ||
            !write_entry(pos, entry)) {
            cur.fat.release(block);
            cur.fat.save(cur.disk);
            return false;
        }

        return true;

    }


    bool File_manager::read_file(const std::string& path, std::vector<char>& data){
        Entry_position pos;
        Directory_entry entry;

        // 查找目标文件并读取目录项。
        if (!locate_entry(path, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (entry.attributes & Config::attr_directory) return false;

        Drive& cur = drives[pos.drive - 'C'];
        std::vector<int> chain = cur.fat.get_chain(entry.first_block);

        std::vector<char> result;
        int remaining = entry.file_size;

        // 逐个读取文件占用的磁盘块。
        for (int block : chain) {
            std::vector<char> bytes = cur.disk.read_block(block);
            if (bytes.empty()) return false;

            // 计算当前块中的有效长度
            int count = std::min(remaining, Config::disk_size);

            result.insert(result.end(), bytes.begin(), bytes.begin() + count);
            remaining -= count;
        }

        if (remaining != 0) return false;

        data = result;
        return true;

    }


    bool File_manager::write_file(const std::string& path, const std::vector<char>& data){
        std::string full = absolute_path(path);

        for (const auto& file : open_files) {
            if (file.path == full && file.mode == "r") return false;
        }

        Entry_position pos;
        Directory_entry entry;

        if (!locate_entry(path, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (entry.attributes & Config::attr_directory) return false;
        if (entry.attributes & Config::attr_read_only) return false;

        Drive& cur = drives[pos.drive - 'C'];

        // 保存原状态，用于写入失败后的恢复。
        Directory_entry old_entry = entry;
        Fat_table old_fat = cur.fat;
        std::vector<int> old_chain = cur.fat.get_chain(entry.first_block);
        std::vector<std::vector<char>> old_data;

        for (int block : old_chain) {
            auto bytes = cur.disk.read_block(block);
            if (bytes.empty()) return false;
            old_data.push_back(bytes);
        }

        // 计算新内容所需的磁盘块数量。
        int size = data.size();
        int count = (size + Config::disk_size - 1) / Config::disk_size;
        int start = entry.first_block;

        if (count == 0) {
            // 清空文件。
            cur.fat.release(start);
            start = Config::fat_end;
        } else if (start == Config::fat_end) {
            // 空文件首次分配。
            start = cur.fat.request(count);
            if (start == -1) return false;
        } else {
            // 调整原磁盘块链。
            if (!cur.fat.resize(start, count)) return false;
        }

        // 按照新的磁盘块链写入数据。
        int offset = 0;
        bool success = true;

        for (int block : cur.fat.get_chain(start)) {
            std::vector<char> bytes(Config::disk_size, 0);

            int length = std::min(size - offset, Config::disk_size);
            std::memcpy(bytes.data(), data.data() + offset, length);

            if (!cur.disk.write(block, bytes)) {
                success = false;
                break;
            }

            offset += length;
        }

        // 更新目录项。
        entry.first_block = start;
        entry.file_size = size;

        // 保存fat以及目录项
        if (success && cur.fat.save(cur.disk) && write_entry(pos, entry)) {
            return true;
        }

        // 写入失败，尝试恢复原来的文件内容与FAT表。
        for (int i = 0; i < old_chain.size(); i++) {
            cur.disk.write(old_chain[i], old_data[i]);
        }

        cur.fat = old_fat;
        cur.fat.save(cur.disk);
        write_entry(pos, old_entry);

        return false;

    }


    bool File_manager::append_file(const std::string& path, const std::vector<char>& data){
        std::vector<char> result;

        if (!read_file(path, result)) return false;
        result.insert(result.end(), data.begin(), data.end());

        return write_file(path, result);

    }


    bool File_manager::delete_file(const std::string& path){
        if (is_open(path)) return false;
        Entry_position pos;
        Directory_entry entry;

        // 找到文件目录项。
        if (!locate_entry(path, pos)) return false;
        if (!read_entry(pos, entry)) return false;

        if (entry.attributes & Config::attr_directory) return false;
        if (entry.attributes & Config::attr_read_only) return false;

        Drive& cur = drives[pos.drive - 'C'];
        Fat_table old_fat = cur.fat;

        // 清空目录项。
        if (!write_entry(pos, Directory_entry{})) return false;
        cur.fat.release(entry.first_block);
        if (cur.fat.save(cur.disk)) return true;

        // 保存失败，尝试恢复原来的状态。
        cur.fat = old_fat;
        cur.fat.save(cur.disk);
        write_entry(pos, entry);

        return false;

    }



    bool File_manager::change_attributes(const std::string& path, bool read_only, bool hidden){
        Entry_position pos;
        Directory_entry entry;

        if (!locate_entry(path, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (entry.attributes & Config::attr_directory) return false;

        // 清除原来的只读和隐藏标志位。
        entry.attributes &= ~(Config::attr_read_only | Config::attr_hidden);

        // 设置新的属性。
        if (read_only) entry.attributes |= Config::attr_read_only;
        if (hidden) entry.attributes |= Config::attr_hidden;

        return write_entry(pos, entry);

    }



    bool File_manager::copy_file(const std::string& source, const std::string& destination){
        Entry_position pos;
        Directory_entry entry;
        std::vector<char> data;

        // 读取源文件内容及属性。
        if (!locate_entry(source, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (!read_file(source, data)) return false;

        // 创建目标文件。
        if (!create_file(destination)) return false;

        // 写入文件内容，并复制原文件属性。
        if (write_file(destination, data) &&
            change_attributes(destination,
                            entry.attributes & Config::attr_read_only,
                            entry.attributes & Config::attr_hidden)) {
            return true;
        }

        // 复制失败，删除新创建的文件。
        delete_file(destination);
        return false;

    }


    bool File_manager::move_file(const std::string& source, const std::string& destination){
        if (is_open(source)) return false;
        std::string from = absolute_path(source);
        std::string to = absolute_path(destination);

        Entry_position old_pos, new_pos;
        Directory_entry entry;

        // 读取源文件目录项。
        if (!locate_entry(from, old_pos)) return false;
        if (!read_entry(old_pos, entry)) return false;
        if (entry.attributes & (Config::attr_directory | Config::attr_read_only))
            return false;

        if (to.size() <= 3) return false;
        if (from == to) return true;

        // 跨盘移动。
        if (from[0] != to[0]) {
            if (!copy_file(from, to)) return false;
            if (delete_file(from)) return true;

            delete_file(to);
            return false;
        }

        // 同盘移动
        int index = to.find_last_of('/');
        std::string parent = to.substr(0, index + 1);
        std::string name = to.substr(index + 1);

        char drive;
        int start;

        if (!locate_directory(parent, drive, start)) return false;
        if (find_entry(drive, start, name, new_pos)) return false;

        Directory_entry moved_entry = entry;
        if (!set_file_name(moved_entry, name)) return false;

        // 同一目录内直接重命名。
        if (from.substr(0, from.find_last_of('/') + 1) == parent) {
            return write_entry(old_pos, moved_entry);
        }

        // 移动到其他目录。
        if (!find_free_entry(drive, start, new_pos)) return false;

        if (write_entry(new_pos, moved_entry) &&
            write_entry(old_pos, Directory_entry{})) {
            return true;
        }

        // 失败时恢复原目录项。
        write_entry(old_pos, entry);
        write_entry(new_pos, Directory_entry{});
        return false;

    }


    bool File_manager::change_directory(const std::string& path){
        char drive;
        int start;

        if (!locate_directory(path, drive, start)) return false;

        cur_address = absolute_path(path);
        return true;

    }


    bool File_manager::list_directory(const std::string& path, std::vector<Directory_entry>& entries){
        char drive;
        int start;

        if (!locate_directory(path, drive, start)) return false;

        Drive& cur = drives[drive - 'C'];
        int count = Config::disk_size / sizeof(Directory_entry);

        std::vector<Directory_entry> result;

        for (int block : cur.fat.get_chain(start)) {
            auto data = cur.disk.read_block(block);
            if (data.empty()) return false;

            for (int i = 0; i < count; i++) {
                Directory_entry entry;

                std::memcpy(&entry, data.data() + i * sizeof(Directory_entry),
                            sizeof(Directory_entry));

                if (entry.name[0] != '\0') {
                    result.push_back(entry);
                }
            }
        }

        entries = result;
        return true;

    }


    bool File_manager::delete_directory(const std::string& path, bool recursive){
        std::string full = absolute_path(path);

        // 根目录、当前目录及其上级目录不能删除。
        if (full.size() <= 3) return false;
        if (cur_address == full || cur_address.find(full + "/") == 0) return false;

        for (const auto& file : open_files) {
            if (file.path.find(full + "/") == 0) return false;
        }

        Entry_position pos;
        Directory_entry entry;

        if (!locate_entry(full, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (!(entry.attributes & Config::attr_directory)) return false;

        // 获取目录中的所有目录项。
        std::vector<Directory_entry> children;
        if (!list_directory(full, children)) return false;

        // 普通删除只允许删除空目录。
        if (!recursive && !children.empty()) return false;

        // 递归删除目录中的内容。
        for (const auto& child : children) {
            std::string name;

            for (char ch : child.name) {
                if (ch == '\0') break;
                name += ch;
            }

            if (child.extension != '\0') {
                name += '.';
                name += child.extension;
            }

            std::string child_path = full + "/" + name;

            if (child.attributes & Config::attr_directory) {
                // 递归删除子目录
                if (!delete_directory(child_path, true)) return false;
            } else {
                if (!delete_file(child_path)) return false;
            }
        }

        // 删除目录本身。
        Drive& cur = drives[pos.drive - 'C'];
        Fat_table old_fat = cur.fat;

        if (!write_entry(pos, Directory_entry{})) return false;

        cur.fat.release(entry.first_block);
        if (cur.fat.save(cur.disk)) return true;

        cur.fat = old_fat;
        cur.fat.save(cur.disk);
        write_entry(pos, entry);

        return false;

    }


    bool File_manager::open_file(const std::string& path, const std::string& mode, const std::string& owner){
        std::string full = absolute_path(path);

        Entry_position pos;
        Directory_entry entry;

        if (!locate_entry(full, pos)) return false;
        if (!read_entry(pos, entry)) return false;
        if (entry.attributes & Config::attr_directory) return false;

        // 只读文件只能以读取模式打开。
        if ((entry.attributes & Config::attr_read_only) && mode != "r")
            return false;

        // 防止重复打开。
        for (const auto& file : open_files) {
            if (file.path == full) return false;
        }

        open_files.push_back({full, mode, owner, 0});
        return true;

    }


    void File_manager::close_file(const std::string& path){
        std::string full = absolute_path(path);

        for (auto it = open_files.begin(); it != open_files.end(); ++it) {
            if (it->path == full) {
                open_files.erase(it);
                return;
            }
        }

    }


    const std::string& File_manager::get_current_directory() const{
        return cur_address;
    }

    const std::vector<char>& File_manager::get_fat(char drive){
        return drives[drive - 'C'].fat.get_table();
    }

    const std::vector<Open_file>& File_manager::get_open_files() const{
        return open_files;
    }

    bool File_manager::is_open(const std::string& path){
        std::string full = absolute_path(path);

        for (const auto& file : open_files) {
            if (file.path == full) return true;
        }

        return false;

    }


} // namespace OS
