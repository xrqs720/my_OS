#pragma once

#include "device/device.h"
#include "device/controller.h"

#include <vector>
#include <deque>
#include <queue>
#include <unordered_map>

namespace OS {
    // 进程申请设备的信息
    struct Device_request {
        int pid;
        char type;
        int remaining_time;
        int device_index = -1;
    };
    

    class Device_manager {
        public:
        void reset();

        // 分配设备
        void request(const Device_request& device_requese);

        // 分配设备
        void assign_devices(char type);

        // 分配控制器
        void assign_controllers();

        // 一次节拍，返回用完设备的进程数组，存的pid
        std::vector<int> step();


        private:
        std::vector<Device> devices;
        std::vector<Controller> controllers;

        // 等待被分配的设备的进程队列（并非空闲设备）
        // std::deque<Device_request> wait_device;
        // std::deque<Device_request> wait_controller;
        std::vector<Device_request> active;

        // 设备类型 → 空闲设备下标队列。
        std::unordered_map<char, std::queue<int>> free_devices;
        // 设备类型 → 等待该类设备的请求队列。
        std::unordered_map<char, std::queue<Device_request>> wait_device;
        std::queue<int> free_controllers;
        std::queue<Device_request> wait_controller;

    };

} // namespace OS
