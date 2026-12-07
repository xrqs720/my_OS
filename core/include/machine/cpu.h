#pragma once

#include "machine/registers.h"

namespace OS {

    class CPU {

        public:
        void reset();

        void my_run();
        
        private:
        Registers cpu_registers;
        
    };

}