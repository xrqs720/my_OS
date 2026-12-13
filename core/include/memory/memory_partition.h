#pragma once



namespace OS {
    

    struct MemoryPartition {
        int start = 0;
        int size = 0;
        // bool is_free = 1;
        // int pid = -1;
        bool operator<(const MemoryPartition& m1) const {
            return start<m1.start;
        }
    };


}