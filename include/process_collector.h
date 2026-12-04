#pragma once

#include "cpu_sampler.h"
#include "process_info.h"

#include <vector>

std::vector<ProcessInfo> collect_processes(CpuSampler& cpu_sampler);
