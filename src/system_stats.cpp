#include "system_stats.h"

#include <fstream>
#include <sstream>
#include <string>

std::optional<MemorySnapshot> parse_system_memory(std::istream& input) {
    MemorySnapshot memory;
    bool has_total = false;
    bool has_available = false;

    std::string line;

    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string key;
        row >> key;

        if (key != "MemTotal:" && key != "MemAvailable:") {
            continue;
        }

        long long value;
        std::string unit;

        if (!(row >> value >> unit) || value < 0 || unit != "kB") {
            return std::nullopt;
        }

        if (key == "MemTotal:") {
            memory.total_kb =
                static_cast<unsigned long long>(value);
            has_total = true;
        } else {
            memory.available_kb =
                static_cast<unsigned long long>(value);
            has_available = true;
        }
    }

    if (input.bad() ||
        !has_total ||
        !has_available ||
        memory.total_kb == 0 ||
        memory.available_kb > memory.total_kb) {
        return std::nullopt;
    }

    return memory;
}

std::optional<MemorySnapshot> read_system_memory() {
    std::ifstream file("/proc/meminfo");

    if (!file) {
        return std::nullopt;
    }

    return parse_system_memory(file);
}

