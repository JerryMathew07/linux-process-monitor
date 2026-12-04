#include "process_info.h"
#include "process_sort.h"
#include "proc_reader.h"
#include "cpu_sampler.h"
#include "terminal_session.h"
#include "process_filter.h"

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
#include <cstddef>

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

struct FilterState {
    std::string text;   // Crrently applied filter.
    std::string draft;  //Text being edited.
    bool editing = false;
};

void display_processes(const std::vector<ProcessInfo>& processes,
                       SortMode mode,
                       int refresh_count,
                       TerminalSize size,
                       std::size_t scroll_offset,
                       const FilterState& filter) {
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

    if(size.rows < 6 || size.columns < 65) {
        print_line("Resize termincal: minimum 65 columns x 6 rows", false);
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
    const int max_processes = size.rows - 5;
    int displayed = 0;

    for (std::size_t index = scroll_offset;
         index < processes.size() && displayed <max_processes;
         ++index){

         const ProcessInfo& process = processes[index];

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

    print_line("");

    const std::size_t first_shown =
        displayed == 0 ? 0 : scroll_offset + 1;

    const std::size_t last_shown =
        displayed == 0
            ? 0
            : scroll_offset + static_cast<std::size_t>(displayed);

    // First footer line: status.
    std::ostringstream status_line;
    status_line << "Refresh #" << refresh_count
                << " | " << first_shown << "-" << last_shown
                << "/" << processes.size()
                << " | Sort: " << sort_mode_name(mode)
                << " | Filter: "
                << (filter.text.empty() ? "all" : filter.text);

    print_line(status_line.str());

    // Second footer line: commands or filter editing.
    if (filter.editing) {
        print_line(
            "/" + filter.draft + "_ | Enter:apply Esc:cancel",
            false);
    } else {
        print_line(
            "c/m/p:sort j/k:scroll /:filter x:clear q:quit",
            false);
    }

    std::cout << "\033[J";
    std::cout.flush();
}

namespace {
    volatile std::sig_atomic_t stop_requested = 0;

    void request_stop(int) {
        stop_requested = 1;
    }
}

void clamp_scroll_offset(std::size_t& offset,
                         std::size_t process_count,
                         TerminalSize size) {
    if (size.rows < 6 || size.columns < 65) {
        return;
    }

    const auto visible_rows =
        static_cast<std::size_t>(size.rows - 5);

    const std::size_t maximum_offset =
        process_count > visible_rows
            ? process_count - visible_rows
            : 0;

    offset = std::min(offset, maximum_offset);
}

int main() {
    try {
        std::signal(SIGINT, request_stop);
        std::signal(SIGTERM, request_stop);

        CpuSampler cpu_sampler;
        TerminalSession terminal;

        SortMode sort_mode = SortMode::Cpu;
        FilterState filter;

        int refresh_count = 0;
        bool running = true;
        std::size_t scroll_offset = 0;

        std::cout << "\033[2J\033[H";

        while (running && !stop_requested) {
            const auto next_refresh =
                std::chrono::steady_clock::now()
                + std::chrono::seconds(1);

            const auto all_processes = collect_processes(cpu_sampler);
            std::vector<ProcessInfo> processes;
            ++refresh_count;

            // Rebuild the visible list from the current complete sample.
            const auto redraw = [&]() {
                auto processes = filter_processes(all_processes, filter.text);

                sort_processes(processes, sort_mode);

                auto window = terminal.size();

                clamp_scroll_offset(
                    scroll_offset, processes.size(), window);

                display_processes(
                    processes,
                    sort_mode,
                    ++refresh_count,
                    window,
                    scroll_offset,
                    filter);
            };

            redraw();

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

                if (filter.editing) {
                    if (*key == '\n' || *key =='\r') {
                        // Apply the completed edit.
                        filter.text = filter.draft;
                        filter.editing = false;
                        scroll_offset = 0;
                    } else if (*key == '\033') {
                        // Cancel without changing the applied filter.
                        filter.draft = filter.text;
                        filter.editing = false;
                    } else if (*key == '\177' || *key == '\b') {
                        if (!filter.draft.empty()) {
                            filter.draft.pop_back();
                        }
                    } else if (*key >= ' ' && *key <= '~') {
                        if (filter.draft.size() < 32) {
                            filter.draft.push_back(*key);
                        }
                    } else {
                        continue;
                    }
                } else {
                    switch (*key) {
                        case '/':
                            filter.draft = filter.text;
                            filter.editing = true;
                            break;

                        case 'x':
                            filter.text.clear();
                            filter.draft.clear();
                            scroll_offset = 0;
                            break;

                        case 'q':
                            running = false;
                            break;

                        case 'c':
                            sort_mode = SortMode::Cpu;
                            scroll_offset = 0;
                            break;

                        case 'm':
                            sort_mode = SortMode::Memory;
                            scroll_offset = 0;
                            break;

                        case 'p':
                            sort_mode = SortMode::Pid;
                            scroll_offset = 0;
                            break;

                        case 'j':
                            if (scroll_offset < processes.size()) {
                                ++scroll_offset;
                            }
                            break;

                        case 'k':
                            if (scroll_offset > 0) {
                                --scroll_offset;
                            }
                            break;

                        default:
                            continue;
                    }
                }

                if (running) {
                    redraw();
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
