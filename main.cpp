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

namespace fs = std::filesystem;

struct ProcessInfo {
    int pid;
    std::string name;
    std::string state;
    unsigned long long rss_kb;
    bool has_rss;

    double cpu_percent = 0.0l;
    bool has_cpu = false;
};

struct CpuSample {
    unsigned long long ticks;
    unsigned long long start_ticks;
    std::chrono::steady_clock::time_point sampled_at;
};

enum class SortMode {
    Cpu,
    Memory,
    Pid
};

std::optional<CpuSample> read_cpu_sample(const fs::path& path){
    std::ifstream file(path);

    if(!file) {
        return std::nullopt;
    }

    // Read the whole file, including any newline within the process name.
    std::ostringstream buffer;
    if (!(buffer << file.rdbuf())) {
        return std::nullopt;
    }

    const std::string text = buffer.str();

    //Field 2 is a name in parenthesis and may contain spaces.
    const auto name_end = text.rfind(')');
    if (name_end == std::string::npos) {
        return std::nullopt;
    }

    // Everything after the name starts at field 3.
    std::istringstream fields(text.substr(name_end + 1));
    std::string ignored;

    // Skip fields 3 through 13.
    for (int field = 3; field <=13; ++field) {
        if(!(fields >> ignored)) {
            return std::nullopt;
        }
    }

    unsigned long long utime;
    unsigned long long stime;

    // Fields 14 and 15.
    if (!(fields >> utime >> stime)) {
        return std::nullopt;
    }

    // Skip fields 16 through 21.
    for (int field = 16; field <= 21; ++field) {
        if(!(fields >> ignored)) {
            return std::nullopt;
        }
    }

    unsigned long long start_ticks;

    //Field 22.
    if (!(fields >> start_ticks)) {
        return std::nullopt;
    }

    return CpuSample{
        utime + stime,
        start_ticks,
        std::chrono::steady_clock::now()
    };
}

void sort_processes(std::vector<ProcessInfo>& processes,
                    SortMode mode) {
    std::sort(processes.begin(), processes.end(),
              [mode](const ProcessInfo& a, const ProcessInfo& b) {
                 switch (mode) {
                    case SortMode::Cpu:
                        if (a.has_cpu != b.has_cpu) {
                            return a.has_cpu;
                        }

                        if (a.has_cpu &&
                            a.cpu_percent != b.cpu_percent) {
                            return a.cpu_percent > b.cpu_percent;
                        }
                        break;

                    case SortMode::Memory:
                        if (a.has_rss != b.has_rss) {
                            return a.has_rss;
                        }

                        if (a.has_rss && a.rss_kb != b.rss_kb) {
                            return a.rss_kb  > b.rss_kb;
                        }
                        break;

                    case SortMode::Pid:
                        break;
                }

                return a.pid < b.pid;
            });
}

const char* sort_mode_name(SortMode mode) {
    switch (mode) {
        case SortMode::Cpu:
            return "CPU";
        case SortMode::Memory:
            return "memory";
        case SortMode::Pid:
            return "PID";
    }

    return "unknown";
}

int main() {
    std::cout << "\033[2J\033[H";
    int refresh_count = 0;
    const long ticks_per_second = sysconf(_SC_CLK_TCK);
    SortMode sort_mode = SortMode::Cpu;

    if(ticks_per_second <= 0) {
        std::cerr <<"Could not determine CPU ticks per second\n";
        return 1;
    }

    std::unordered_map<int, CpuSample> previous_samples;

    while (true) {
        const auto next_refresh =
            std::chrono::steady_clock::now() + std::chrono::seconds(1);

        std::vector<ProcessInfo> processes;
        std::unordered_map<int, CpuSample> current_samples;

        try {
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
                    current_samples.emplace(process_pid, *sample);

                    const auto previous = previous_samples.find(process_pid);

                    if(previous != previous_samples.end()) {
                        const CpuSample& old = previous->second;

                        // Only compare samples from the same process instance.
                        if (old.start_ticks == sample->start_ticks &&
                            sample->ticks >= old.ticks) {

                            const double elapsed =
                                std::chrono::duration<double>(
                                    sample->sampled_at - old.sampled_at
                                ).count();

                            if (elapsed > 0.0) {
                                const double cpu_seconds =
                                    static_cast<double>(sample->ticks - old.ticks)
                                    / ticks_per_second;

                                cpu_percent = cpu_seconds / elapsed * 100;
                                has_cpu = true;
                            }
                        }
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
        } catch (const fs::filesystem_error& error) {
            std::cerr << "Cannot scan /proc: " << error.what() << '\n';
            return 1;
        }

        previous_samples.swap(current_samples);

        sort_processes(processes, sort_mode);

        std::cout << "\033[H";

        std::cout << std::left
                  << std::setw(10) << "PID"
                  << std::setw(25) << "NAME"
                  << std::setw(10) << "CPU %"
                  << std::setw(14) << "RSS (kB)"
                  << "STATE\n";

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

            if(process.has_cpu) {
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
                     << process.state << '\n';
            ++displayed;
        }
        std::cout << "\nRefresh #" << ++refresh_count
                  << " | Interval: 1 second | Sort: " 
                  << sort_mode_name(sort_mode)
                  << " | Ctrl+C to quit\n";
        std::cout << "\033[J";
        std::cout.flush();

        std::this_thread::sleep_until(next_refresh);
    }
    return 0;
}
