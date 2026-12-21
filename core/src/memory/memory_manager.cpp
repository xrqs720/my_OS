
#include "memory/memory_manager.h"
#include "system/config.h"

// #include "memory_partition.h"

const int inf = 0x3f3f3f3f;

namespace OS {

    void Memory_manager::reset() {
        partitions.clear();
        partitions.push_back(MemoryPartition{0, Config::memory_size});
    }

    void Memory_manager::release(int start,int size) {

        partitions.push_back({start,size});
        std::sort(partitions.begin(),partitions.end());

        // 合并
        int pre_st = -1, pre_sz = -1, i = 1;
        std::vector<int> removed_pos;
        for(auto &[st,sz] : partitions){
            if(pre_st == -1){
                pre_st = st;
                pre_sz = sz;
                continue;
            }
            if(pre_st + pre_sz == st){
                // partitions.erase()；
                removed_pos.push_back(i-1);
                st = pre_st;
                sz += pre_sz;
            }
            pre_st = st;
            pre_sz = sz;
            i++;
        }
        for (int it = (int)removed_pos.size() - 1;it >= 0; it--) {
            partitions.erase(partitions.begin() + removed_pos[it]);
        }

    }

    int Memory_manager::request(int size) {

        // 最优适应分配算法
        int pos = -1,mn = inf;
        for(auto [st,sz] : partitions){
            if(sz >= size){
                if(sz < mn){
                    mn = sz;
                    pos = st;
                }
            }
        }
        if(pos == -1)return -1;
        
        // 分配
        int i = 0;
        for(auto &[st,sz] : partitions){
            if(st == pos && mn == size){
                partitions.erase(partitions.begin() + i);
                break;
            }else if(st == pos){
                st += size;
                sz -= size;
                break;
            }
            i++;
        }
        return pos;
    }
    
    const std::vector<MemoryPartition>& Memory_manager::get_free_partitions() const {
        return partitions;
    }

} // namespace name
