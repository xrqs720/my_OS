#pragma once

#include "process/process.h"
#include "machine/memory.h"
#include "memory/memory_manager.h"
#include "machine/cpu.h"
#include "system/config.h"

#include <vector>
#include <queue>
#include <deque>

/*
创建 → 就绪 → dispatch → 运行
                         ├─ 时间片到 → preempt → 就绪
                         ├─ 请求等待 → block → 阻塞 → wake → 就绪
                         └─ 结束     → destroy → 空白位置
*/

namespace OS {

    // 维护就绪队列的
    struct ReadyItem {
        int slot;         // PCB表中的下标
        long long score;  // 优先级
        long long order;  // 入队序号

        bool operator<(const ReadyItem& other) const {
            // 分数越大越优先。
            if (score != other.score) {
                return score < other.score;
            }
            return order > other.order;
        }
    };

    class Process_manager {

        public:
        void reset();

        void refresh_ready_queue();

        const PCB* current_process();

        // 查找pid进程在pcb_table中的下标
        int find(int pid);

        // 整合内存，减少内存碎片
        void compact(Memory& Memory, Memory_manager& memory_manager);

        // 创建新进程，返回值为pid
        int creat(const std::string& source_path,
                const std::vector<char>& program,
                int priority,
                Memory& memory,
                Memory_manager& memory_manager);

        bool dispatch(CPU& cpu);

        void preempt(CPU& cpu);

        void block(CPU& cpu, Block_reason reason);

        void wake(int pid);

        void destroy(int pid, Memory& memory,
             Memory_manager& memory_manager);
        
        void account_tick();


        // 获取当前进程管理状态。
        const std::vector<PCB>& get_pcb_table() const;
        int get_running_slot() const;
        std::vector<int> get_ready_slots();
        std::vector<int> get_blocked_slots() const;
        std::vector<int> get_free_slots() const;

        private:
        std::vector<PCB> pcb_table = std::vector<PCB>(Config::pcb_count);
        // 需要注意：装的下标
        std::queue<int> free_pcb;
        std::deque<int> block_pcb;
        std::priority_queue<ReadyItem> ready_pcb;

        int slot = -1;
        int next_pid = 1;
        int next_order = 0;
        
    };
    
    
} // namespace OS
