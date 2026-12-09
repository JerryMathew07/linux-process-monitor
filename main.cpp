#include "process_info.h"
#include "process_sort.h"
#include "process_reader.h"
#include "cpu_sampler.h"
#include "terminal_session.h"
#include "process_filter.h"
#include "process_collector.h"
#include "terminal_ui.h"
#include "system_stats.h"

#include <iostream>
#include <vector>
#include <chrono>
#include <exception>
#include <csignal>
#include <cstddef>
#include <signal.h>
#include <stdexcept>

namespace {
    volatile std::sig_atomic_t stop_requested = 0;
    volatile std::sig_atomic_t suspend_requested = 0;

    void request_stop(int) {
        stop_requested = 1;
    }

    void request_suspend(int) {
        suspend_requested = 1;
    }

    void install_handler(int signal_number, void (*handler)(int)) {
        struct sigaction action {};
        action.sa_handler = handler;
        sigemptyset(&action.sa_mask);
        action.sa_flags = 0;

        if (sigaction(signal_number, &action, nullptr) == -1) {
            throw std::runtime_error("Could not install signal handler");
        }
    }
}

int main() {
    try {
        install_handler(SIGINT, request_stop);
        install_handler(SIGTERM, request_stop);
        install_handler(SIGTSTP, request_suspend);

        CpuSampler cpu_sampler;
        TerminalSession terminal;
        SystemCpuSampler system_cpu_sampler;

        SortMode sort_mode = SortMode::Cpu;
        FilterState filter;

        int refresh_count = 0;
        bool running = true;
        std::size_t scroll_offset = 0;

        while (running && !stop_requested) {

            if (suspend_requested) {
                suspend_requested = 0;

                terminal.suspend();

                if (stop_requested) {
                    break;
                }

                // Start fresh samples instead of measuring across the suspension.
                cpu_sampler = CpuSampler{};
                system_cpu_sampler = SystemCpuSampler{};
            }

            const auto next_refresh =
                std::chrono::steady_clock::now()
                + std::chrono::seconds(1);

            const auto all_processes = collect_processes(cpu_sampler);
            const auto memory = read_system_memory();

            const auto system_cpu_percent =
                system_cpu_sampler.observe(read_system_cpu());

            std::vector<ProcessInfo> processes;
            ++refresh_count;

            // Filter and sort the current sample.
            const auto rebuild_visible_processes = [&]() {
                processes = filter_processes(all_processes, filter.text);
                sort_processes(processes, sort_mode);
            };

            // Render the existing visible list.
            const auto redraw = [&]() {
                const auto window = terminal.size();

                clamp_scroll_offset(
                    scroll_offset, processes.size(), window);

                display_processes(
                    processes,
                    sort_mode,
                    refresh_count,
                    window,
                    scroll_offset,
                    filter,
                    memory,
                    system_cpu_percent);
            };

            // Every new sample needs an initial rebuild and render.
            rebuild_visible_processes();
            redraw();

            while (running && !stop_requested && !suspend_requested) {
                const auto now = std::chrono::steady_clock::now();

                if (now >= next_refresh) {
                    break;
                }

                const auto remaining =
                    std::chrono::ceil<std::chrono::milliseconds>(
                        next_refresh - now);

                const auto key =
                    terminal.read_key(static_cast<int>(remaining.count()));

                if (!key || stop_requested || suspend_requested) {
                    continue;
                }

                bool needs_rebuild = false;

                if (filter.editing) {
                    if (*key == '\n' || *key == '\r') {
                        // Apply the completed edit.
                        filter.text = filter.draft;
                        filter.editing = false;
                        scroll_offset = 0;
                        needs_rebuild = true;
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
                            needs_rebuild = true;
                            break;

                        case 'q':
                            running = false;
                            break;

                        case 'c':
                            sort_mode = SortMode::Cpu;
                            scroll_offset = 0;
                            needs_rebuild = true;
                            break;

                        case 'm':
                            sort_mode = SortMode::Memory;
                            scroll_offset = 0;
                            needs_rebuild = true;
                            break;

                        case 'p':
                            sort_mode = SortMode::Pid;
                            scroll_offset = 0;
                            needs_rebuild = true;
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
                    if (needs_rebuild) {
                        rebuild_visible_processes();
                    }

                    redraw();
                }
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "\nMonitor error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
