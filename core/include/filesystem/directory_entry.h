#pragma once

#include "system/config.h"

namespace OS {
    
    struct Directory_entry {
        char name[3]{};
        char extension = 0;
        // 文件属性
        unsigned char attributes = 0;
        char first_block = Config::fat_end;
        unsigned short file_size = 0;
    };

    static_assert(sizeof(Directory_entry) == 8);
    

} // namespace OS
