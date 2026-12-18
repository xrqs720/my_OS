#pragma once


namespace OS {

    struct Device {
        char type;
        int id;
        
        int owner_pid = -1;
        int controller_index = -1;
    };
    
    
} // namespace OS
