#include "process_sort.h"

#include <algorithm>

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
                              return a.rss_kb > b.rss_kb;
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
