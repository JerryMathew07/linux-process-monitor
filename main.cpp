#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

int main() {
    std::cout << std::left
              << std::setw(10) << "PID"
              << std::setw(25) << "NAME"
              << std::setw(14) << "RSS (kB)"
              << "STATE\n";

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
	    const std::string display_name = name.size() > 24 ? name.substr(0, 21) + "..." : name;

            std::cout << std::left
                      << std::setw(10) << pid
                      << std::setw(25) << display_name
                      << std::setw(14)
                      << (has_rss ? std::to_string(rss_kb) : "N/A")
                      << state << '\n';
        }
    } catch (const fs::filesystem_error& error) {
        std::cerr << "Cannot scan /proc: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
