#pragma once

#include <string>

struct ProcessInfo {
    int pid;
    std::string name;
    std::string state;
    unsigned long long rss_kb;
    bool has_rss;
    double cpu_percent = 0.0;
    bool has_cpu = false;
};
