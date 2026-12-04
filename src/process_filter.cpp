#include "process_filter.h"

std::vector<ProcessInfo> filter_processes(
    const std::vector<ProcessInfo>& processes,
    const std::string& name_filter) {

    std::vector<ProcessInfo> matches;

    for (const ProcessInfo& process : processes) {
        if (name_filter.empty() ||
            process.name.find(name_filter) != std::string::npos) {
            matches.push_back(process);
        }
    }

    return matches;
}
