#include "process_info.h"
#include "process_sort.h"
#include "proc_reader.h"
#include "cpu_sampler.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <thread>
#include <optional>
#include <unordered_map>
#include <unistd.h>
#include <exception>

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

        std::ifstream status(entry.path() / "status");

        // A process may exit before we open its status file.
        // Permissions may also prevent us from reading it.
        if (!status) {
            continue;
        }

        std::string name;
        std::string state;
        std::string line;

        unsigned long long rss_kb = 0;
        bool has_rss = false;

        while (std::getline(status, line)) {
            std::istringstream row(line);
            std::string key;
            row >> key;

            if (key == "Name:") {
                std::getline(row >> std::ws, name);
            } else if (key == "State:") {
                std::getline(row >> std::ws, state);
            } else if (key == "VmRSS:") {
                if (row >> rss_kb) {
                   has_rss = true;
                }
            }
        }

        // Skip incomplete records.
        if (name.empty() || state.empty()) {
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
            name,
            state,
            rss_kb,
            has_rss,
            cpu_percent,
            has_cpu
        });
    }

    cpu_sampler.finish_refresh();
    return processes;
}

void display_processes(const std::vector<ProcessInfo>& processes,
                       SortMode mode,
                       int refresh_count) {
    std::cout << "\033[H";

    std::cout << std::left
              << std::setw(10) << "PID"
              << std::setw(25) << "NAME"
              << std::setw(10) << "CPU %"
              << std::setw(14) << "RSS (kB)"
              << "STATE\033[K\n";

    int displayed = 0;

    for (const ProcessInfo& process : processes) {
        if (displayed >= 15) {
            break;
        }

        const std::string display_name =
            process.name.size() > 24
                ? process.name.substr(0, 21) + "..."
                : process.name;

        std::string cpu_text = "N/A";

        if (process.has_cpu) {
            std::ostringstream formatted;
            formatted << std::fixed
                      << std::setprecision(1)
                      << process.cpu_percent;

            cpu_text = formatted.str();
        }

        std::cout << std::left
                  << std::setw(10) << process.pid
                  << std::setw(25) << display_name
                  << std::setw(10) << cpu_text
                  << std::setw(14)
                  << (process.has_rss
                          ? std::to_string(process.rss_kb)
                          : "N/A")
                  << process.state << "\033[K\n";

        ++displayed;
    }

    std::cout << "\033[K\nRefresh #" << refresh_count
              << " | Interval: 1 second | Sort: "
              << sort_mode_name(mode)
              << " | Ctrl+C to quit\033[K\n";

    std::cout << "\033[J";
    std::cout.flush();
}

int main() {
    try {
        CpuSampler cpu_sampler;
        SortMode sort_mode = SortMode::Cpu;
        int refresh_count = 0;

        std::cout << "\033[2J\033[H";

        while (true) {
            const auto next_refresh =
                std::chrono::steady_clock::now()
                + std::chrono::seconds(1);

            auto processes = collect_processes(cpu_sampler);

            sort_processes(processes, sort_mode);

            display_processes(processes, sort_mode, ++refresh_count);

            std::this_thread::sleep_until(next_refresh);
        }
    } catch (const fs::filesystem_error& error) {
        std::cerr << "\nCannot scan /proc: "
                  << error.what() << '\n';
        return 1;
    }

    return 0;
}
