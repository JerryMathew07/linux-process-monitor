#include "system_stats.h"

#include <fstream>
#include <sstream>
#include <string>
#include <charconv>
#include <cstddef>
#include <system_error>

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

std::optional<SystemCpuSnapshot> parse_system_cpu(std::istream& input) {
    std::string line;

    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string label;
        row >> label;

        if(label != "cpu") {
            continue;
        }

        SystemCpuSnapshot snapshot;

        for (auto& ticks : snapshot.ticks) {
            std::string token;

            if(!(row >> token)) {
                return std::nullopt;
            }

            const char* begin = token.data();
            const char* end = begin + token.size();

            const auto result = std::from_chars(begin, end, ticks);

            if (result.ec != std::errc{} || result.ptr != end) {
                return std::nullopt;
            }
        }

        return snapshot;
    }

    return std::nullopt;
}

std::optional<SystemCpuSnapshot> read_system_cpu() {
    std::ifstream file("/proc/stat");

    if(!file) {
        return std::nullopt;
    }

    return parse_system_cpu(file);
}

std::optional<double> SystemCpuSampler::observe(
    const std::optional<SystemCpuSnapshot>& current) {

    if(!current) {
        previous_.reset();
        return std::nullopt;
    }

    const auto old = previous_;
    previous_ = current;

    if (!old) {
        return std::nullopt;
    }

    double total_delta = 0.0;
    double busy_delta = 0.0;

    for (std::size_t index = 0; index < current->ticks.size(); ++index) {
        if (current->ticks[index] < old->ticks[index]) {
            return std::nullopt;
        }

        const double delta =
            static_cast<double>(
                current->ticks[index] - old->ticks[index]);

        total_delta += delta;

        // Exclude idle, I/O wait, and time stolen by the hypervisor.
        if (index != 3 && index != 4 && index != 7) {
            busy_delta +=delta;
        }
    }

    if(total_delta <= 0.0) {
        return std::nullopt;
    }

    return busy_delta / total_delta * 100.0;
}
