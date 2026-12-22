
#include "system/kernel.h"
#include <ctime>
#include <iomanip>
#include <sstream>

namespace OS {

    void Kernel::reset() {
        cur_slick = 0;
        cpu.reset();
        clock.reset();
        memory.reset();
        memory_manager.reset();
        process_manager.reset();
        device_manager.reset();
        results.clear();
        events.clear();
        last_instruction.clear();
        instruction_address = -1;
        instruction_bytes = 0;
    }


    void Kernel::add_event(const std::string& category, const std::string& message){
        events.push_back({clock.get_ticks(), category, message});
    }


    bool Kernel::init(){
        if(!file_manager.init()) return false;
        reset();
        
        add_event("模拟系统", "初始化完成");
        return true;
    }

    
    File_manager& Kernel::get_file_manager(){
        return file_manager;
    }

    
    int Kernel::run_file(const std::string& path, int priority){
        std::string full = file_manager.absolute_path(path);

        Entry_position pos;
        Directory_entry entry;

        if(!file_manager.locate_entry(full, pos)) return -1;
        if(!file_manager.read_entry(pos, entry)) return -1;
        if(entry.extension != 'e') return -1;

        std::vector<char> data;
        if(!file_manager.read_file(full, data)) return -1;

        int pid = process_manager.creat(full, data, priority, memory, memory_manager);
        if(pid != -1){
            add_event("进程", "创建进程P " + std::to_string(pid));
        }

        return pid;
    }

       
    void Kernel::compact_memory(){
        process_manager.compact(memory, memory_manager);
        add_event("内存", "完成内存紧凑");
    }

    
    bool Kernel::save_result(const PCB& pcb, int value){
        int tick = clock.get_ticks();
        results.push_back({tick, pcb.pid, pcb.source_path, value});

        std::string path = "C:/out";
        Entry_position pos;

        if(!file_manager.locate_entry(path, pos)){
            if(!file_manager.create_file(path)) return false;
        }

        // 模拟时钟记录进程结束的节拍，电脑时间用于区分不同次运行。
        std::time_t now = std::time(nullptr);
        std::ostringstream output;
        output << pcb.source_path << ' ' << value
               << " | tick=" << tick
               << " | " << std::put_time(std::localtime(&now), "%Y-%m-%d %H:%M:%S")
               << '\n';

        std::string text = output.str();

        std::vector<char> data(text.begin(), text.end());

        return file_manager.append_file(path, data);
    }


    void Kernel::step() {
        last_instruction.clear();
        instruction_address = -1;
        instruction_bytes = 0;

        clock.step();
        // 唤醒刚完成I/O的进程
        for (int pid : device_manager.step()) {
            process_manager.wake(pid);
            add_event("中断", "进程 P" + std::to_string(pid) + " 设备操作完成");
        }

        bool dispatched = process_manager.dispatch(cpu);

        const PCB* pcb_temp = process_manager.current_process();
        if (pcb_temp == nullptr) return;

        const PCB& pcb = *pcb_temp;

        std::string process_name = "进程 P" + std::to_string(pcb.pid);

        if (dispatched) {
            add_event("进程", "调度" + process_name);
        }

        // 保存旧指令
        int old_pc = cpu.save_registers().pc;

        int start = pcb.memory_start;
        int size = pcb.memory_size;
        std::string text = cpu.fetch(memory, start, size);
        if(text.size() == 0 ||text.back() != ';'){ 
            process_manager.destroy(pcb.pid, memory, memory_manager);
            cur_slick = 0;
            return;
        }
        cpu.trans_ins(text);

        last_instruction = text;
        instruction_address = start + old_pc;
        instruction_bytes = cpu.save_registers().pc - old_pc;

        cpu.run();
        cur_slick++;
        process_manager.account_tick();

        Registers cur_register = cpu.save_registers();

        if((cur_register.psw & 0b0001) > 0){
            // 进程结束 交还cpu
            if (!save_result(pcb, cur_register.dr)) {
                add_event("文件", "保存执行结果失败");
            }
            add_event("中断", process_name + " 执行结束");

            process_manager.destroy(pcb.pid, memory, memory_manager);
            cur_slick = 0;

        }else if((cur_register.psw & 0b0010) > 0){
            // I/O阻塞
            device_manager.request({
                pcb.pid,
                cur_register.ir.device_type,
                cur_register.ir.operand
            });

            add_event("中断", process_name + " 申请设备 " + cur_register.ir.device_type);

            cur_register.psw &= ~0b0010u;
            cpu.load_registers(cur_register);
            process_manager.block(cpu, Block_reason::io);
            cur_slick = 0;

        }else if(cur_slick >= max_slick){
            // 时间片用完 交还cpu
            add_event("中断", process_name + " 时间片用完");

            process_manager.preempt(cpu);
            cur_slick = 0;

        }
    }


    void Kernel::collect_directory(const std::string& path, System_snapshot& snapshot){
        std::vector<Directory_entry> entries;

        // 获取当前目录下的所有目录项
        if (!file_manager.list_directory(path, entries)) return;

        // 特判C D盘
        if (path == "C:/" || path == "D:/") {
            Directory_entry root;
            root.name[0] = path[0];
            root.attributes = Config::attr_directory;
            root.first_block = Config::disk_root;
            snapshot.files.push_back({path, root});
        }

        for (const auto& entry : entries) {
            std::string name;

            for (char ch : entry.name) {
                if (ch == '\0') break;
                name += ch;
            }

            if (entry.extension != '\0') {
                name += '.';
                name += entry.extension;
            }

            std::string full = path;
            if (full.back() != '/') full += '/';
            full += name;

            snapshot.files.push_back({full, entry});

            if (entry.attributes & Config::attr_directory) {
                collect_directory(full, snapshot);
            }
        }

    }


    System_snapshot Kernel::get_snapshot(){
        System_snapshot snapshot;

        // 系统与CPU状态。
        snapshot.tick = clock.get_ticks();
        snapshot.time_slice = max_slick;
        snapshot.registers = cpu.save_registers();

        snapshot.last_instruction = last_instruction;
        snapshot.instruction_address = instruction_address;
        snapshot.instruction_bytes = instruction_bytes;

        // 进程状态。
        snapshot.running_slot = process_manager.get_running_slot();
        snapshot.pcb_table = process_manager.get_pcb_table();
        snapshot.ready_slots = process_manager.get_ready_slots();
        snapshot.blocked_slots = process_manager.get_blocked_slots();
        snapshot.free_slots = process_manager.get_free_slots();

        if (snapshot.running_slot != -1) {
            snapshot.remaining_slice = max_slick - cur_slick;

            // 运行进程的最新寄存器数据位于CPU中。
            snapshot.pcb_table[snapshot.running_slot].context =
                snapshot.registers;
        }

        // 内存状态。
        snapshot.memory_size = Config::memory_size;
        snapshot.free_partitions = memory_manager.get_free_partitions();

        // 设备状态。
        snapshot.devices = device_manager.get_devices();
        snapshot.controllers = device_manager.get_controllers();
        snapshot.active_requests = device_manager.get_active_requests();
        snapshot.waiting_device = device_manager.get_waiting_device();
        snapshot.waiting_controller = device_manager.get_waiting_controller();

        // 文件系统状态。
        snapshot.fat_tables[0] = file_manager.get_fat('C');
        snapshot.fat_tables[1] = file_manager.get_fat('D');
        snapshot.open_files = file_manager.get_open_files();
        snapshot.current_directory = file_manager.get_current_directory();

        collect_directory("C:/", snapshot);
        collect_directory("D:/", snapshot);

        // 运行记录。
        snapshot.results = results;
        snapshot.events = events;

        return snapshot;

    }


    
} // namespace OS
