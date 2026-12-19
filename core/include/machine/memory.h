#pragma once

#include "system/config.h"

#include <vector>

namespace OS
{
    
    class Memory {

        public:
        void write(int pos,char value);

        char read(int pos) const;

        void load(int pos,const std::vector<char>& data);

        void clear(int pos,int len);

        void reset();

        private:
        std::vector<char> memory = std::vector<char>(Config::memory_size);


    };

} // namespace OS
