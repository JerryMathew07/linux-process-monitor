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

namespace fs = std::filesystem;

struct ProcessInfo {
    int pid;
    std::string name;
    std::string state;
    unsigned long long rss_kb;
    bool has_rss;
};

int main() {
    std::cout << "\033[2J\033[H";
    int refresh_count = 0;

    while (true) {
        const auto next_refresh = 
            std::chrono::steady_clock::now() + std::chrono::seconds(1);

        std::vector<ProcessInfo> processes;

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

                processes.push_back({
                    std::stoi(pid),
                    name,
                    state,
                    rss_kb,
                    has_rss
                });
            }
        } catch (const fs::filesystem_error& error) {
            std::cerr << "Cannot scan /proc: " << error.what() << '\n';
            return 1;
        }

        std::sort(processes.begin(), processes.end(),
                  [](const ProcessInfo& a, const ProcessInfo& b) {
                      // Processes with reported memory come first.
                      if (a.has_rss != b.has_rss) {
                          return a.has_rss;
                      }

                      // Larger memory usage comes first.
                      if (a.has_rss && a.rss_kb != b.rss_kb) {
                          return a.rss_kb > b.rss_kb;
                      }

                      return a.pid < b.pid;
                   });

        std::cout << "\033[H";

        std::cout << std::left
                  << std::setw(10) << "PID"
                  << std::setw(25) << "NAME"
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

            std::cout << std::left
                      << std::setw(10) << process.pid
                      << std::setw(25) << display_name
                      << std::setw(14)
                      << (process.has_rss
                             ? std::to_string(process.rss_kb)
                             : "N/A")
                     << process.state << '\n';
            ++displayed;
         }
        std::cout << "\nRefresh #" << ++refresh_count
                  <<" | Interval: 1 second | Sort: memory | Ctrl+C to quit\n";
        std::cout << "\033[J";
        std::cout.flush();

        std::this_thread::sleep_until(next_refresh);
    }
    return 0;
}
