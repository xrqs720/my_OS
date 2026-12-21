
#include "process/process_manager.h"

namespace OS {

    void Process_manager::reset() {
        free_pcb = std::queue<int>{};

        block_pcb.clear();

        ready_pcb = std::priority_queue<ReadyItem>{};

        for (int i = 0; i < (int)pcb_table.size(); i++) {
            pcb_table[i] = PCB{};
            free_pcb.push(i);
        }

        slot = -1;
        next_pid = 1;
        next_order = 0;
    }

    // 字面意思
    void Process_manager::refresh_ready_queue(){
        std::priority_queue<ReadyItem> new_ready;

        while(!ready_pcb.empty()){
            ReadyItem it = ready_pcb.top();
            ready_pcb.pop();

            PCB& pcb = pcb_table[it.slot];
            it.score = pcb.priority + pcb.wait_time - pcb.executed_time;
            new_ready.push(it);
        }

        ready_pcb.swap(new_ready);

        // for(auto& pcb : pcb_table){
        //     if(pcb.pid == -1) continue;

        //     if(pcb.state == Processstate::ready){
        //         int pos = find(pcb.pid);
        //         int priority = pcb.priority + pcb.wait_time - pcb.executed_time;
        //         new_ready.push({pos, priority, next_order++});
        //     }
        // }
        // ready_pcb = new_ready;
    }

    
    const PCB* Process_manager::current_process(){
        if(slot == -1) return NULL;
        return &pcb_table[slot];
    }


    int Process_manager::find(int pid){
        if(pid == -1){
            return -1;
        }

        for(int i = 0; i < (int)pcb_table.size(); i++){
            if(pcb_table[i].pid == pid){
                return i;
            }
        }
        return -1;
    }

    void Process_manager::compact(Memory& memory,
                              Memory_manager& memory_manager) {
        std::vector<int> slots;
        // 收集所有有效 PCB 的下标。
        for (int i = 0; i < (int)pcb_table.size(); i++) {
            if (pcb_table[i].pid != -1) {
                slots.push_back(i);
            }
        }

        // 根据进程的内存起始地址排序。
        std::sort(slots.begin(), slots.end(), [this](int a, int b) {
            return pcb_table[a].memory_start < pcb_table[b].memory_start;
        });

        // 下一段程序应该移动到的位置。
        int start = 0;

        for (int pos : slots) {
            PCB& pcb = pcb_table[pos];

            // 将进程的程序内容向前搬移。
            if (start != pcb.memory_start) {
                for (int i = 0; i < pcb.memory_size; i++) {
                    char value = memory.read(pcb.memory_start + i);
                    memory.write(start + i, value);
                }
            }

            // 更新进程的内存起点。
            pcb.memory_start = start;
            start += pcb.memory_size;
        }

        // 全部移动完成后，清空剩余的内存区域。
        memory.clear(start, Config::memory_size - start);

        // 重建空闲分区表。
        memory_manager.reset();
        if (start > 0) {
            memory_manager.request(start);
        }
    }


    int Process_manager::creat(const std::string& source_path,
                const std::vector<char>& program,
                int priority,
                Memory& memory,
                Memory_manager& memory_manager){
        // 创建
        if(free_pcb.empty() || program.empty()){
            return -1;
        }

        int pos = free_pcb.front();
        // free_pcb.pop();

        int sz = program.size();
        int start = memory_manager.request(sz);
        if(start == -1){
            compact(memory, memory_manager);
            start = memory_manager.request(sz);
        }

        if(start == -1){
            return -1;
        }

        // 内存空间足够，申请下来了
        free_pcb.pop();
        pcb_table[pos] = PCB{};
        pcb_table[pos].pid = next_pid++;
        pcb_table[pos].priority = priority;
        pcb_table[pos].memory_start = start;
        pcb_table[pos].memory_size = sz;
        pcb_table[pos].source_path = source_path;
        pcb_table[pos].name = source_path.substr(
            source_path.find_last_of('/') + 1
        );
        ready_pcb.push({pos, priority, next_order++});

        // 程序装入内存
        memory.load(start, program);

        return pcb_table[pos].pid;
        
    }

    // 调度
    bool Process_manager::dispatch(CPU& cpu){
        if(slot != -1 || ready_pcb.empty()){
            return false;
        }

        // 刷新就绪队列
        refresh_ready_queue();

        slot = ready_pcb.top().slot;
        ready_pcb.pop();

        PCB& pcb = pcb_table[slot];
        pcb.state = Processstate::running;

        // int start = pcb.memory_start;
        // int sz = pcb.memory_size;

        cpu.load_registers(pcb.context);
        return true;
    }

    // 抢占
    void Process_manager::preempt(CPU& cpu){
        if(slot == -1){
            return;
        }

        PCB& pcb = pcb_table[slot];
        pcb.context = cpu.save_registers();

        int priority = pcb.priority + pcb.wait_time - pcb.executed_time;
        pcb.state = Processstate::ready;
        ready_pcb.push({slot, priority, next_order++});

        slot = -1;

    }

    // 阻塞进程
    void Process_manager::block(CPU& cpu, Block_reason reason){
        if(slot == -1) return;

        PCB& pcb = pcb_table[slot];
        pcb.context = cpu.save_registers();
        pcb.state = Processstate::blocked;
        pcb.reason = reason;

        block_pcb.push_back(slot);
        slot = -1;

    }


    // 唤醒进程
    void Process_manager::wake(int pid){
        int pos = find(pid);
        if(pos == -1) return;

        PCB& pcb = pcb_table[pos];
        if(pcb.state != Processstate::blocked) return;
        pcb.state = Processstate::ready;
        pcb.reason = Block_reason::none;

        // for(auto i:block_pcb){
        //     if(i == pos){
        //         block_pcb.erase(i);
        //         break;
        //     }
        // }
        block_pcb.erase(std::find(block_pcb.begin(), block_pcb.end(), pos));

        int priority = pcb.priority + pcb.wait_time - pcb.executed_time;
        ready_pcb.push({pos, priority, next_order++});

    }

    // 结束进程
    void Process_manager::destroy(int pid, Memory& memory,
            Memory_manager& memory_manager){
        // 实现
        int pos = find(pid);
        if(pos == -1 || pos != slot){
            return;
        }

        PCB& pcb = pcb_table[pos];
        memory.clear(pcb.memory_start, pcb.memory_size);
        memory_manager.release(pcb.memory_start, pcb.memory_size);

        pcb = PCB{};
        free_pcb.push(pos);
        slot = -1;
    }


    void Process_manager::account_tick(){
        for(PCB& pcb : pcb_table){
            if(pcb.pid == -1) continue;

            if(pcb.state == Processstate::ready){
                pcb.wait_time += 1;
            }else if(pcb.state == Processstate::running){
                pcb.executed_time += 1;
            }
        }


    }

    
    const std::vector<PCB>& Process_manager::get_pcb_table() const {
        return pcb_table;
    }

    int Process_manager::get_running_slot() const {
        return slot;
    }

    std::vector<int> Process_manager::get_ready_slots() {
        // 刷新动态优先级，按照当前调度顺序获取PCB下标。
        refresh_ready_queue();
        auto queue = ready_pcb;
        std::vector<int> result;

        while (!queue.empty()) {
            result.push_back(queue.top().slot);
            queue.pop();
        }

        return result;
    }

    std::vector<int> Process_manager::get_blocked_slots() const {
        return std::vector<int>(block_pcb.begin(), block_pcb.end());
    }

    std::vector<int> Process_manager::get_free_slots() const {
        // 遍历副本，保留原队列内容。
        auto queue = free_pcb;
        std::vector<int> result;

        while (!queue.empty()) {
            result.push_back(queue.front());
            queue.pop();
        }

        return result;
    }

} // namespace OS
