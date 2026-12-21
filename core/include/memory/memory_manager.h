#pragma once

#include "memory/memory_partition.h"

#include <vector>

#include <algorithm>

namespace OS {
    
    class Memory_manager {
        public:
        void reset();

        void release(int start,int size);
        
        // 返回分配的内存的起点
        int request(int size);

        // bool release(int pid);

        // int request(int pid,int size);
        

        // 获取空闲内存分区表。
        const std::vector<MemoryPartition>& get_free_partitions() const;

        private:
        std::vector<MemoryPartition> partitions;


    };


}