#pragma once

#include "process_info.h"
#include "process_sort.h"
#include "terminal_session.h"
#include "system_stats.h"

#include <cstddef>
#include <string>
#include <vector>
#include <optional>

struct FilterState {
    std::string text;
    std::string draft;
    bool editing = false;
};

void clamp_scroll_offset(std::size_t& offset,
                         std::size_t process_count,
                         TerminalSize size);

void display_processes(const std::vector<ProcessInfo>& processes,
                       SortMode mode,
                       int refresh_count,
                       TerminalSize size,
                       std::size_t scroll_offset,
                       const FilterState& filter,
                       const std::optional<MemorySnapshot>& memory,
                       const std::optional<double>& system_cpu_percent);
