#pragma once

#include "system/config.h"

#include <iostream>

namespace OS {


    class Clock {

        public:
        void reset();
        void step();
        int get_ticks();
        int get_time_slice();
        void set_time_slice(int t);


        private:
        int ticks = 0;

        int time_slice = Config::time_slice; 

    };
    
} // namespace OS


