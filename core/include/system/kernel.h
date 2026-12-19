#pragma once

#include "machine/clock.h"
#include "machine/cpu.h"
#include "machine/disk.h"
#include "machine/memory.h"
#include "memory/memory_manager.h"
#include "process/process_manager.h"
#include "device/device_manager.h"

#include <string>
#include <vector>

namespace OS {

    class Kernel {
        public:
        void reset();
        
        void step();
        
        private:
        CPU cpu;
        Clock clock;
        Memory memory;
        Memory_manager memory_manager;
        Process_manager process_manager;
        Device_manager device_manager;

        int cur_slick = 0;
        int max_slick = clock.get_time_slice();
    };

}