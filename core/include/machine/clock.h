#pragma once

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

        int time_slice = 300; 

    };
    
} // namespace OS


