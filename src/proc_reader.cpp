#include "proc_reader.h"

#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

std::optional<CpuSample> read_cpu_sample(const fs::path& path){
    std::ifstream file(path);
    std::string text;

    if(!std::getline(file, text, '\0')) {
        return std::nullopt;
    }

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
