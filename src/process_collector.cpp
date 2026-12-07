#include "process_collector.h"
#include "process_reader.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

std::vector<ProcessInfo> collect_processes(CpuSampler& cpu_sampler) {

    std::vector<ProcessInfo> processes;

    for (const auto& entry : fs::directory_iterator("/proc")) {
        const std::string pid = entry.path().filename().string();

        // Process directories have names containing only digits.
        const bool is_pid = !pid.empty() &&
            std::all_of(pid.begin(), pid.end(), [](char c) {
                return c >= '0' && c <= '9';
            });

        if (!is_pid) {
            continue;
        }

        const auto status =
            read_process_status(entry.path() / "status");

        if (!status) {
            continue;
        }

        const int process_pid = std::stoi(pid);

        double cpu_percent = 0.0;
        bool has_cpu = false;

        const auto sample = read_cpu_sample(entry.path() / "stat");

        if (sample) {
            const auto usage = cpu_sampler.observe(process_pid, *sample);

            if (usage.has_value()) {
                cpu_percent = *usage;
                has_cpu = true;
            }
        }

        processes.push_back({
            process_pid,
            status->name,
            status->state,
            status->rss_kb,
            status->has_rss,
            cpu_percent,
            has_cpu
        });
    }

    cpu_sampler.finish_refresh();
    return processes;
}
