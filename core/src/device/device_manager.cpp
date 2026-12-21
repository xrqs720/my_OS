
#include "device/device_manager.h"
#include "system/config.h"

namespace OS {

    void Device_manager::reset(){
        devices.clear();
        controllers.clear();

        for (int i = 1; i <= Config::device_a_count; i++) {
            devices.push_back({'A', i});
        }
        for (int i = 1; i <= Config::device_b_count; i++) {
            devices.push_back({'B', i});
        }
        for (int i = 1; i <= Config::device_c_count; i++) {
            devices.push_back({'C', i});
        }
        for (int i = 1; i <= Config::controller_count; i++) {
            controllers.push_back({i});
        }

        active.clear();
        free_devices.clear();
        wait_device.clear();
        free_controllers = {};
        wait_controller = {};

        for (int i = 0; i < devices.size(); i++) {
            free_devices[devices[i].type].push(i);
        }

        for (int i = 0; i < controllers.size(); i++) {
            free_controllers.push(i);
        }
    }

    void Device_manager::request(const Device_request& device_requese){
        wait_device[device_requese.type].push(device_requese);
        assign_devices(device_requese.type);
        assign_controllers();

    }

    void Device_manager::assign_devices(char type){
        auto& free = free_devices[type];
        auto& wait = wait_device[type];

        while(!free.empty() && !wait.empty()){
            int pos = free.front();
            free.pop();

            Device_request req = wait.front();
            wait.pop();

            devices[pos].owner_pid = req.pid;
            req.device_index = pos;

            wait_controller.push(req);
        }
        // assign_controllers();
    }

    void Device_manager::assign_controllers(){
        auto& free = free_controllers;
        auto& wait = wait_controller;

        while(!free.empty() && !wait.empty()){
            int pos = free.front();
            free.pop();

            Device_request req = wait.front();
            wait.pop();

            controllers[pos].device_index = req.device_index;
            devices[req.device_index].controller_index = pos;

            active.push_back(req);
        }
    }

    std::vector<int> Device_manager::step(){
        std::vector<int> finished;

        for(auto it = active.begin(); it != active.end(); ){
            it->remaining_time--;
            if(it->remaining_time > 0){
                it++;
                continue;
            }

            // 回收设备和控制器
            auto req = *it;
            Device& device = devices[it->device_index];
            Controller& controller = controllers[device.controller_index];

            finished.push_back(device.owner_pid);

            free_controllers.push(device.controller_index);
            free_devices[req.type].push(req.device_index);

            device.controller_index = -1;
            device.owner_pid = -1;
            controller.device_index = -1;

            it = active.erase(it);

            // 重新分配设备
            assign_devices(req.type);
        }

        if(!finished.empty()){
            assign_controllers();
        }

        return finished;
    }
    
    const std::vector<Device>& Device_manager::get_devices() const {
        return devices;
    }

    const std::vector<Controller>& Device_manager::get_controllers() const {
        return controllers;
    }

    const std::vector<Device_request>& Device_manager::get_active_requests() const {
        return active;
    }

    std::vector<Device_request> Device_manager::get_waiting_device() const {
        std::vector<Device_request> result;

        // 逐类遍历设备等待队列的副本。
        for (const auto& item : wait_device) {
            auto queue = item.second;

            while (!queue.empty()) {
                result.push_back(queue.front());
                queue.pop();
            }
        }

        return result;
    }

    std::vector<Device_request> Device_manager::get_waiting_controller() const {
        auto queue = wait_controller;
        std::vector<Device_request> result;

        while (!queue.empty()) {
            result.push_back(queue.front());
            queue.pop();
        }

        return result;
    }

} // namespace OS
