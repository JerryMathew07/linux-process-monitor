#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <istream>
#include <string>

struct ProcessStatus {
    std::string name;
    std::string state;
    unsigned long long rss_kb = 0;
    bool has_rss = false;
};

std::optional<ProcessStatus> parse_process_status(std::istream& input);

std::optional<ProcessStatus> read_process_status(
    const std::filesystem::path& path);

struct CpuSample {
    unsigned long long ticks;
    unsigned long long start_ticks;
    std::chrono::steady_clock::time_point sampled_at;
};

std::optional<CpuSample> parse_cpu_sample(std::istream& input);

std::optional<CpuSample> read_cpu_sample(
    const std::filesystem::path& path);

