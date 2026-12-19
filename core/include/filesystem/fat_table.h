#pragma once

#include "system/config.h"
#include "machine/disk.h"

#include <vector>

namespace OS {

    class Fat_table {
        public:
        void reset();

        // 申请count个盘块
        int request(int count);

        // 获取磁盘链
        std::vector<int> get_chain(int start);

        // 回收
        void release(int start);

        bool load(Disk& disk);

        bool save(Disk& disk);

        bool resize(int start, int count);

        const std::vector<char>& get_table();



        private:
        std::vector<char> table = 
            std::vector<char>
            (Config::disk_count, Config::fat_free);

        

    };

} // namespace OS
