#include "process_info.h"
#include "process_sort.h"
#include "proc_reader.h"
#include "cpu_sampler.h"
#include "terminal_session.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <optional>
#include <unordered_map>
#include <unistd.h>
#include <exception>
#include <csignal>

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

void display_processes(const std::vector<ProcessInfo>& processes,
                       SortMode mode,
                       int refresh_count,
                       TerminalSize size) {
    std::cout << "\033[H";

    // Leave the last column unused to avoid automatic wrapping.
    const int width = std::max(0, size.columns - 1);

    const auto print_line = [width](std::string text,
                                    bool newline = true) {
        // Keep output to printable ASCII for predictable column widths.
        // This also prevents control characters from affecting the terminal.
        for (char& c: text) {
            const auto byte = static_cast<unsigned char>(c);

            if (byte < 32 || byte > 126) {
                c = '?';
            }
        }

        if (text.size() > static_cast<std::size_t>(width)) {
            text.resize(static_cast<std::size_t>(width));
        }

        std::cout << text << "\033[K";

        if (newline) {
            std::cout << '\n';
        }
    };

    if(size.rows < 5 || size.columns < 65) {
        print_line("Resize termincal: minimum 65 columns x 5 rows", false);
        std::cout << "\033[J";
        std::cout.flush();
        return;
    }

    std::ostringstream header;
    header << std::left
           << std::setw(10) << "PID"
           << std::setw(25) << "NAME"
           << std::setw(10) << "CPU %"
           << std::setw(14) << "RSS (kB)"
           << "STATE";

    print_line(header.str());

    //Reserve space for the header, blank line, footer, and bottom margin.
    const int max_processes = size.rows - 4;
    int displayed = 0;

    for (const ProcessInfo& process : processes) {
        if (displayed >= max_processes) {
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

        std::ostringstream row;

        row  << std::left
             << std::setw(10) << process.pid
             << std::setw(25) << display_name
             << std::setw(10) << cpu_text
             << std::setw(14)
             << (process.has_rss
                          ? std::to_string(process.rss_kb)
                          : "N/A")
             << process.state;

        print_line(row.str());
        ++displayed;
    }

    std::ostringstream footer;
    footer << "Refresh #" << refresh_count
           << "| Sort: " << sort_mode_name(mode)
           << " | c/m/p:sort q:quit";

    print_line(footer.str(), false);

    std::cout << "\033[J";
    std::cout.flush();
}

namespace {
    volatile std::sig_atomic_t stop_requested = 0;

    void request_stop(int) {
        stop_requested = 1;
    }
}

int main() {
    try {
        std::signal(SIGINT, request_stop);
        std::signal(SIGTERM, request_stop);

        CpuSampler cpu_sampler;
        TerminalSession terminal;

        SortMode sort_mode = SortMode::Cpu;
        int refresh_count = 0;
        bool running = true;

        std::cout << "\033[2J\033[H";

        while (running && !stop_requested) {
            const auto next_refresh =
                std::chrono::steady_clock::now()
                + std::chrono::seconds(1);

            auto processes = collect_processes(cpu_sampler);

            sort_processes(processes, sort_mode);
            display_processes(processes, sort_mode, ++refresh_count, terminal.size());

            // Handle input until the next sampling deadline.
            while (running && !stop_requested) {
                const auto now = std::chrono::steady_clock::now();

                if (now >= next_refresh) {
                    break;
                }

                const auto remaining =
                    std::chrono::ceil<std::chrono::milliseconds>(
                        next_refresh - now);

                const auto key =
                    terminal.read_key(static_cast<int>(remaining.count()));

                if (!key || stop_requested) {
                    continue;
                }

                switch (*key) {
                    case 'q':
                        running = false;
                        break;

                    case 'c':
                        sort_mode = SortMode::Cpu;
                        break;

                    case 'm':
                        sort_mode = SortMode::Memory;
                        break;

                    case 'p':
                        sort_mode = SortMode::Pid;
                        break;

                    default:
                        continue;
                }

                if (running) {
                    sort_processes(processes, sort_mode);
                    display_processes(processes, sort_mode, refresh_count, terminal.size());
                }
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "\nMonitor error: " << error.what() << '\n';
        return 1;
    }

    std::cout << '\n';
    return 0;
}
