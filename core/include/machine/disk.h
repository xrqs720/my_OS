#pragma once

#include "system/config.h"

#include <fstream>
#include <string>
#include <vector>
#include <filesystem>

namespace OS {
    
    class Disk {
        public:
        // 创建/打开一个固定大小的模拟硬盘（8192）
        bool open(const std::string& path);

        std::vector<char> read_block(int index);

        bool write(int index, const std::vector<char> data);


        private:
        std::fstream file;

    };

} // namespace name
