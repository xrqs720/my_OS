
#include "machine/clock.h"

namespace OS {
    
    void Clock::reset () {
        ticks = 0;
    }

    void Clock::step () {
        ticks++;
    }

    int  Clock::get_ticks () {
        return ticks;
    }

    int Clock::get_time_slice () {
        return time_slice;
    }

    void Clock::set_time_slice (int t) {
        if(t<=0){
            std::cout<<"尼玛"<<std::endl;
            return;
        }
        time_slice = t;
    }

} // namespace OS
