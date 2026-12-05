#pragma once

#include <istream>
#include <optional>

struct MemorySnapshot {
    unsigned long long total_kb = 0;
    unsigned long long available_kb = 0;
};

std::optional<MemorySnapshot> parse_system_memory(std::istream& input);

std::optional<MemorySnapshot> read_system_memory();
