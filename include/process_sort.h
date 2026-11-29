#pragma once

#include "process_info.h"

#include <vector>

enum class SortMode {
    Cpu,
    Memory,
    Pid
};

void sort_processes(std::vector<ProcessInfo>& processes,
                    SortMode mode);

const char* sort_mode_name(SortMode mode);

