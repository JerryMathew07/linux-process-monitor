#include "cpu_sampler.h"

#include <chrono>
#include <stdexcept>
#include <unistd.h>

CpuSampler::CpuSampler()
    : ticks_per_second_(sysconf(_SC_CLK_TCK)) {
    if (ticks_per_second_ <= 0) {
        throw std::runtime_error(
            "Could not determine CPU ticks per second");
    }
}

std::optional<double> CpuSampler::observe(
    int pid, const CpuSample& sample) {

    current_samples_.insert_or_assign(pid, sample);

    const auto previous = previous_samples_.find(pid);

    if(previous == previous_samples_.end()) {
        return std::nullopt;
    }

    const CpuSample& old = previous->second;

    if (old.start_ticks != sample.start_ticks ||
        sample.ticks < old.ticks) {
        return std::nullopt;
    }

    const double elapsed =
        std::chrono::duration<double>(
            sample.sampled_at - old.sampled_at
        ).count();

    if (elapsed <=0.0) {
        return std::nullopt;
    }

    const double cpu_seconds =
        static_cast<double>(sample.ticks - old.ticks)
        / ticks_per_second_;

    return cpu_seconds / elapsed * 100.0;
}

void CpuSampler::finish_refresh() {
    previous_samples_.swap(current_samples_);
    current_samples_.clear();
}
