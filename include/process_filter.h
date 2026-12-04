#pragma once

#include "process_info.h"

#include <string>
#include <vector>

std::vector<ProcessInfo> filter_processes(
    const std::vector<ProcessInfo>& processes,
    const std::string& name_filter);
