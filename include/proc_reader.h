#pragma once

#include <chrono>
#include <filesystem>
#include <optional>

struct CpuSample {
    unsigned long long ticks;
    unsigned long long start_ticks;
    std::chrono::steady_clock::time_point sampled_at;
};

std::optional<CpuSample> read_cpu_sample(
    const std::filesystem::path& path);

