
#include "system/kernel.h"

namespace OS {

    void Kernel::reset() {
        cur_slick = 0;
        cpu.reset();
        clock.reset();
        memory.reset();
        memory_manager.reset();
        process_manager.reset();
        device_manager.reset();
    }

    void Kernel::step() {
        clock.step();
        // 唤醒刚完成I/O的进程
        for (int pid : device_manager.step()) {
            process_manager.wake(pid);
        }
        process_manager.dispatch(cpu);

        const PCB* pcb_temp = process_manager.current_process();
        if(pcb_temp == NULL) return;
        const PCB& pcb = *pcb_temp;

        int start = pcb.memory_start;
        int size = pcb.memory_size;
        std::string text = cpu.fetch(memory, start, size);
        if(text.size() == 0 ||text.back() != ';'){ 
            process_manager.destroy(pcb.pid, memory, memory_manager);
            cur_slick = 0;
            return;
        }
        cpu.trans_ins(text);

        cpu.run();
        cur_slick++;
        process_manager.account_tick();

        Registers cur_register = cpu.save_registers();

        if((cur_register.psw & 0b0001) > 0){
            // 进程结束 交还cpu
            process_manager.destroy(pcb.pid, memory, memory_manager);
            cur_slick = 0;

        }else if((cur_register.psw & 0b0010) > 0){
            // I/O阻塞
            device_manager.request({
                pcb.pid,
                cur_register.ir.device_type,
                cur_register.ir.operand
            });

            cur_register.psw &= ~0b0010u;
            cpu.load_registers(cur_register);
            process_manager.block(cpu, Block_reason::io);
            cur_slick = 0;

        }else if(cur_slick >= max_slick){
            // 时间片用完 交还cpu
            process_manager.preempt(cpu);
            cur_slick = 0;

        }
    }
    
} // namespace OS
