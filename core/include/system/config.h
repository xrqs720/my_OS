#pragma once

namespace OS::Config {

    // 内存与进程。
    inline constexpr int memory_size = 512;
    inline constexpr int pcb_count = 10;
    inline constexpr int time_slice = 5;

    // 设备与控制器。
    inline constexpr int device_a_count = 3;
    inline constexpr int device_b_count = 2;
    inline constexpr int device_c_count = 1;
    inline constexpr int controller_count = 2;

    // 每块磁盘的参数。
    inline constexpr int disk_count = 128;
    inline constexpr int disk_size = 64;

    // fat表以及根目录等
    inline constexpr int fat_count =
    (disk_count + disk_size - 1) / disk_size;

    inline constexpr int disk_root = fat_count;
    inline constexpr int data_start = disk_root + 1;

    // 表示空闲磁盘块
    inline constexpr int fat_free = 0;        
    // 表示FAT 链结束
    inline constexpr int fat_end = -1;

    // 文件属性标志位。
    // 目录
    inline constexpr unsigned char attr_directory = 0b00000001;
    // 只读
    inline constexpr unsigned char attr_read_only  = 0b00000010;
    // 隐藏
    inline constexpr unsigned char attr_hidden     = 0b00000100;
}