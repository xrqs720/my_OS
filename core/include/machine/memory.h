#pragma once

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
        std::vector<char> memory = std::vector<char>(512);


    };

} // namespace OS
