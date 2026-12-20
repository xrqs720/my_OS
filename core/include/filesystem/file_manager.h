#pragma once

#include "system/config.h"
#include "machine/disk.h"
#include "filesystem/fat_table.h"
#include "filesystem/directory_entry.h"

#include <string>
#include <sstream>

namespace OS {
    
    struct Drive {
        Disk disk;
        Fat_table fat;
    };

    struct Entry_position {
        char drive; // 盘符
        int block;  // 磁盘块编号
        int index;  // 目录项下标
    };

    struct Open_file {
        std::string path;   // 文件完整路径
        std::string mode;   // 打开模式
        std::string owner;  // 打开者
        int position = 0;   // 当前读写位置
    };

    class File_manager {
        public:
        // 格式化
        bool format(char drive);

        // 初始化
        bool init();

        // 读取指定位置的目录项
        bool read_entry(const Entry_position& pos, Directory_entry& entry);

        // 写入指定位置的目录项
        bool write_entry(const Entry_position& pos, const Directory_entry& entry);

        // 在指定目录中查找文件或子目录
        bool find_entry(char drive, int dir_start,
                        const std::string& name, Entry_position& pos);

        // 查找空闲目录项，必要时扩容子目录
        bool find_free_entry(char drive, int dir_start, Entry_position& pos);

        // 将相对路径转换为绝对路径
        std::string absolute_path(const std::string& path);

        // 根据路径找到目录的起始磁盘块
        bool locate_directory(const std::string& path, char& drive, int& start);

        // 根据完整路径找到文件的目录项
        bool locate_entry(const std::string& path, Entry_position& pos);

        // 把名字拆分装到目录项
        bool set_file_name(Directory_entry& entry, const std::string& name);

        // 创建普通文件
        bool create_file(const std::string& path, bool overwrite = false);

        // 创建目录
        bool create_directory(const std::string& path);

        // 读取整个文件
        bool read_file(const std::string& path, std::vector<char>& data);

        // 写入整个文件
        bool write_file(const std::string& path, const std::vector<char>& data);
        
        // 在文件末尾追加内容
        bool append_file(const std::string& path, const std::vector<char>& data);

        // 删除文件
        bool delete_file(const std::string& path);

        // 修改文件属性
        bool change_attributes(const std::string& path, bool read_only, bool hidden);


        // 复制文件
        bool copy_file(const std::string& source, const std::string& destination);

        // 移动文件
        bool move_file(const std::string& source, const std::string& destination);

        // 目录管理
        // 切换当前目录 cur_address
        bool change_directory(const std::string& path);

        // 获取指定目录下的所有目录项。
        bool list_directory(const std::string& path, std::vector<Directory_entry>& entries);


        // 删除目录，recursive表示是否递归删除子目录和文件。
        bool delete_directory(const std::string& path, bool recursive = false);

        //打开文件管理
        // 打开文件。
        bool open_file(const std::string& path, const std::string& mode,
                    const std::string& owner);

        // 关闭文件。
        void close_file(const std::string& path);


        // get
        const std::string& get_current_directory() const;

        const std::vector<char>& get_fat(char drive);

        const std::vector<Open_file>& get_open_files() const;

        // 判断文件是否已经打开。
        bool is_open(const std::string& path);




        private:
        Drive drives[2];
        std::string cur_address = "";
        std::vector<Open_file> open_files;


    };
    
} // namespace OS
