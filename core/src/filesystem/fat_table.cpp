
#include "filesystem/fat_table.h"

namespace OS {

    void Fat_table::reset(){
        table.assign(Config::disk_count, Config::fat_free);
        for(int i = 0; i < Config::data_start; i++){
            table[i] = Config::fat_end;
        }
    }

    int Fat_table::request(int count){
        std::vector<int> chain;
        int i = Config::data_start, j = 0;
        while(i < Config::disk_count && j < count){
            if(table[i] == 0){
                chain.push_back(i);
                j++;
            }
            i++;
        }

        if(j!=count){
            return -1;
        }

        for(int i=0; i < chain.size()-1; i++){
            table[chain[i]]=chain[i+1];
        }
        table[chain.back()] = Config::fat_end;

        return chain[0];
    }

    std::vector<int> Fat_table::get_chain(int start){
        std::vector<int> chain;
        int i = start;
        
        while(i != Config::fat_end){
            chain.push_back(i);
            i = table[i];
        }
        
        return chain;
    }

    void Fat_table::release(int start){
        std::vector<int> chain = get_chain(start);

        for (int index : chain) {
            table[index] = Config::fat_free;
        }
    }

    bool Fat_table::load(Disk& disk){
        std::vector<char> temp(Config::disk_count);

        for(int i = 0; i < Config::fat_count; i++){
            std::vector<char> data = disk.read_block(i);
            if(data.empty()) return false;

            for(int j = 0; j < Config::disk_size; j++){
                int pos = i * Config::disk_size + j;

                temp[pos] = data[j];
            }
        }

        table.swap(temp);
        return true;
    }

    bool Fat_table::save(Disk& disk){
        for (int i = 0; i < Config::fat_count; i++) {
            std::vector<char> data(Config::disk_size, 0);
            for (int j = 0; j < Config::disk_size; j++) {
                int pos = i * Config::disk_size + j;

                data[j] = table[pos];
            }

            if (!disk.write(i, data)) return false;
        }

        return true;
    }

    bool Fat_table::resize(int start, int count){
        std::vector<int> chain = get_chain(start);
        int size = chain.size();

        if(count > size){
            int extra_size = count - size;
            int  new_start = request(extra_size);

            if(new_start == -1)return false;
            table[chain.back()] = new_start;

        }else if(count < size){
            table[chain[count - 1]] = Config::fat_end;
            release(chain[count]);
        }

        return true;
    }

    const std::vector<char>& Fat_table::get_table(){
        return table;
    }

    
} // namespace OS
