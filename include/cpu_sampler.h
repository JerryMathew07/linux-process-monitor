#pragma once

#include "process_reader.h"
#include "system_stats.h"

#include <optional>
#include <unordered_map>

class CpuSampler {
public:
    CpuSampler();

    std::optional<double> observe(int pid, const CpuSample& sample);

    void finish_refresh();

private:
    long ticks_per_second_;

    std::unordered_map<int, CpuSample> previous_samples_;
    std::unordered_map<int, CpuSample> current_samples_;
};

class SystemCpuSampler {
public:
    std::optional<double> observe(
        const std::optional<SystemCpuSnapshot>& current);

private:
    std::optional<SystemCpuSnapshot> previous_;
};
