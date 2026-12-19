
#include "machine/disk.h"

namespace OS {
    
    bool Disk::open(const std::string& path){
        if (file.is_open()) {
            file.close();
        }
        file.clear();
        if (!std::filesystem::exists(path)) {
            std::ofstream out(path, std::ios::binary);

            std::vector<char> data(
                Config::disk_count * Config::disk_size, 0
            );

            out.write(data.data(), data.size());
            if (out.fail()) return false;
        }

        file.open(path, std::ios::in | std::ios::out | std::ios::binary);
        return file.is_open();
    }

    std::vector<char> Disk::read_block(int index){
        std::vector<char> data(Config::disk_size);
        // 清除文件错误状态
        file.clear();

        // 将读取位置移动到指定磁盘块的开头。
        file.seekg(index * Config::disk_size);

        // 将磁盘内容读取到data中。
        file.read(data.data(), data.size());

        if (file.fail()) return {};

        return data;
    }

    bool Disk::write(int index, const std::vector<char> data){
        file.clear();

        // 将写入位置移动到指定磁盘块的开头。
        file.seekp(index * Config::disk_size);

        file.write(data.data(), data.size());
        file.flush();

        return !file.fail();
    }


} // namespace OS
