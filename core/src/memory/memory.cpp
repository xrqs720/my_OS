
#include "machine/memory.h"

// #include 

namespace OS
{

    void Memory::reset() {
        for (char& value : memory) {
            value = 0;
        }
    }

    void Memory::write(int pos, char value) {
        memory[pos] = value;
    }

    char Memory::read(int pos) const {
        return memory[pos];
    }

    void Memory::load(int pos, const std::vector<char>& data) {
        for(int i = 0; i < data.size(); i++){
            write(pos + i, data[i]);
        }
    }

    void Memory::clear(int pos,int len) {
        for(int i = 0; i < len; i++){
            write(pos + i, 0);
        }
    }


    
} // namespace OS
