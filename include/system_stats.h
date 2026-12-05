#pragma once

#include <istream>
#include <optional>
#include <array>

struct MemorySnapshot {
    unsigned long long total_kb = 0;
    unsigned long long available_kb = 0;
};

std::optional<MemorySnapshot> parse_system_memory(std::istream& input);

std::optional<MemorySnapshot> read_system_memory();

struct SystemCpuSnapshot {
    // user, nice, system, idle, iowait, irq, softirq, steal
    std::array<unsigned long long, 8> ticks{};
};

std::optional<SystemCpuSnapshot> parse_system_cpu(std::istream& input);

std::optional<SystemCpuSnapshot> read_system_cpu();

class SystemCpuSampler {
public:
    std::optional<double> observe(
        const std::optional<SystemCpuSnapshot>& current);

private:
    std::optional<SystemCpuSnapshot> previous_;
};
