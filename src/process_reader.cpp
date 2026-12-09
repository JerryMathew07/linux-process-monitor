#include "process_reader.h"
#include "unsigned_parser.h"

#include <fstream>
#include <sstream>
#include <string>
#include <limits>

namespace fs = std::filesystem;

std::optional<CpuSample> parse_cpu_sample(std::istream& input) {
    std::string text;

    if(!std::getline(input, text, '\0') || input.bad()) {
        return std::nullopt;
    }

    //Field 2 is a name in parentheses and may contain spaces.
    const auto name_end = text.rfind(')');
    if (name_end == std::string::npos) {
        return std::nullopt;
    }

    // Everything after the name starts at field 3.
    std::istringstream fields(text.substr(name_end + 1));
    std::string ignored;

    // Skip fields 3 through 13.
    for (int field = 3; field <= 13; ++field) {
        if(!(fields >> ignored)) {
            return std::nullopt;
        }
    }

    unsigned long long utime;
    unsigned long long stime;

    // Fields 14 and 15.
    if (!read_unsigned(fields, utime) ||
        !read_unsigned(fields, stime)) {
        return std::nullopt;
    }

    // Skip fields 16 through 21.
    for (int field = 16; field <= 21; ++field) {
        if(!(fields >> ignored)) {
            return std::nullopt;
        }
    }

    unsigned long long start_ticks;

    // Field 22.
    if (!read_unsigned(fields, start_ticks)) {
        return std::nullopt;
    }

    const auto maximum =
        std::numeric_limits<unsigned long long>::max();

    if (utime > maximum - stime) {
        return std::nullopt;
    }

    return CpuSample{
        utime + stime,
        start_ticks,
        std::chrono::steady_clock::now()
    };
}

std::optional<CpuSample> read_cpu_sample(const fs::path& path) {
    std::ifstream file(path);

    if(!file) {
        return std::nullopt;
    }

    return parse_cpu_sample(file);
}

std::optional<ProcessStatus> parse_process_status(std::istream& input) {
    ProcessStatus status;
    std::string line;

    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string key;
        row >> key;

        if (key == "Name:") {
            std::getline(row >> std::ws, status.name);
        } else if (key == "State:") {
            std::getline(row >> std::ws, status.state);
        } else if (key == "VmRSS:") {
            long long value;
            std::string unit;

            if ((row >> value >> unit) &&
                value >= 0 &&
                unit == "kB") {
                status.rss_kb =
                    static_cast<unsigned long long>(value);
                status.has_rss = true;
            }
        }
    }

    if (input.bad() || status.name.empty() || status.state.empty()) {
        return std::nullopt;
    }

    return status;
}

std::optional<ProcessStatus> read_process_status(
    const std::filesystem::path& path) {

    std::ifstream file(path);

    if(!file) {
        return std::nullopt;
    }

    return parse_process_status(file);
}
