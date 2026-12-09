#include "process_info.h"
#include "process_sort.h"
#include "process_filter.h"

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

void require_pids(const std::vector<ProcessInfo>& processes,
                  const std::vector<int>& expected,
                  const std::string& message) {
    std::vector<int> actual;

    for (const ProcessInfo& process : processes) {
        actual.push_back(process.pid);
    }

    if (actual != expected) {
        throw std::runtime_error(message);
    }
}

int main() {
    try {
        // Fields: PID, name, state, RSS, has RSS, CPU %, has CPU.
        const std::vector<ProcessInfo> original{
            {40, "worker-a", "S (sleeping)", 200, true, 10.0, true},
            {10, "systemd",  "S (sleeping)", 100, true, 30.0, true},
            {30, "worker-b", "S (sleeping)", 200, true, 10.0, true},
            {20, "idle",     "S (sleeping)",   0, true, 0.0,  true},
            { 5,  "kernel",   "I (idle)",    999, false, 999.0, false},
            { 7, "helper",   "S (sleeping)", 888, false, 888.0, false}
        };

        auto processes = original;
        sort_processes(processes, SortMode::Cpu);

        require_pids(
            processes,
            {10, 30, 40, 20, 5, 7},
            "CPU sort should order by availability, usage, then PID");

        processes = original;
        sort_processes(processes, SortMode::Memory);

        require_pids(
            processes,
            {30, 40, 10, 20, 5, 7},
            "Memory sort should order by availability, usage, then PID");

        processes = original;
        sort_processes(processes, SortMode::Pid);

        require_pids(
            processes,
            {5, 7, 10, 20, 30, 40},
            "PID sort should use ascending PID order");

        // Empty input should remain empty.
        std::vector<ProcessInfo> empty;
        sort_processes(empty, SortMode::Cpu);

        require_pids(empty, {}, "Sorting empty input should be safe");

        // An empty filter preserves every process and its original order.
        require_pids(
            filter_processes(original, ""),
            {40, 10, 30, 20, 5, 7},
            "Empty filter should preserve all processes");

        // Match within the name, not just at the beginning.
        require_pids(
            filter_processes(original, "ork"),
            {40, 30},
            "Substring filter should preserve matching processes in order");

        require_pids(
            filter_processes(original, "WORKER"),
            {},
            "Name filtering should be case-sensitive");

        require_pids(
            filter_processes(original, "missing"),
            {},
            "Unmatched filter should produce an empty list");

        require_pids(
            filter_processes(empty, ""),
            {},
            "Filtering empty input should produce an empty list");

        std::cout << "All process list tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
}
