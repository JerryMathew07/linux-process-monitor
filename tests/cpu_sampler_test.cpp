#include "cpu_sampler.h"

#include <chrono>
#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

int main() {
    try {
        const long hz = sysconf(_SC_CLK_TCK);
        require(hz > 0, "Invalid clock tick rate");

        const auto ticks_per_second =
            static_cast<unsigned long long>(hz);

        const auto base = std::chrono::steady_clock::now();

        CpuSampler sampler;

        // First observation: there is no previous sample.
        auto usage = sampler.observe(
            42, CpuSample{1000, 10, base});

        require(!usage.has_value(),
                "First sample should have no CPU percentage");

        sampler.finish_refresh();

        // One CPU second consumed over one elapsed second.
        const auto busy_ticks = 1000 + ticks_per_second;

        usage = sampler.observe(
            42,
            CpuSample{
                busy_ticks,
                10,
                base + std::chrono::seconds(1)
            });

        require(usage.has_value() &&
                    std::abs(*usage - 100.0) < 0.000001,
                "One busy core should report 100 percent");

        sampler.finish_refresh();

        // No additional CPU time: valid zero usage.
        usage = sampler.observe(
            42,
            CpuSample{
                busy_ticks,
                10,
                base + std::chrono::seconds(2)
            });

        require(usage.has_value() &&
                    std::abs(*usage) < 0.000001,
                "Unchanged counters should report zero");

        sampler.finish_refresh();

        // Same PID, different start time: a new process.
        usage = sampler.observe(
            42,
            CpuSample{
                2000,
                20,
                base + std::chrono::seconds(3)
            });

        require(!usage.has_value(),
                "Reused PID should establish a new baseline");

        sampler.finish_refresh();

        // A decreasing counter must not produce a huge percentage.
        usage = sampler.observe(
            42,
            CpuSample{
                1999,
                20,
                base + std::chrono::seconds(4)
            });

        require(!usage.has_value(),
                "Decreasing counters should be rejected");

        sampler.finish_refresh();

        // Complete a refresh with no observed processes.
        sampler.finish_refresh();

        usage = sampler.observe(
            42,
            CpuSample{
                2100,
                20,
                base + std::chrono::seconds(6)
            });

        require(!usage.has_value(),
                "Missing processes should be removed from history");

        sampler.finish_refresh();

        // Identical timestamps cannot produce a percentage.
        usage = sampler.observe(
            42,
            CpuSample{
                2200,
                20,
                base + std::chrono::seconds(6)
            });

        require(!usage.has_value(),
                "Zero elapsed time should be rejected");

        std::cout << "All CPU sampler tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
}

