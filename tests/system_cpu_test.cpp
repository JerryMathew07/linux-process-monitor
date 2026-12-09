#include "cpu_sampler.h"
#include "system_stats.h"

#include <array>
#include <cmath>
#include <exception>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::optional<SystemCpuSnapshot> parse(const std::string& text) {
    std::istringstream input(text);
    return parse_system_cpu(input);
}

std::optional<double> calculate(const SystemCpuSnapshot& before,
                                const SystemCpuSnapshot& after) {
    SystemCpuSampler sampler;

    require(!sampler.observe(before),
            "First sample should not produce a percentage");

    return sampler.observe(after);
}

void require_percentage(const std::optional<double>& actual,
                        double expected,
                        const std::string& message) {
    require(actual.has_value() &&
                std::abs(*actual - expected) < 0.000001,
            message);
}

int main() {
    try {
        // Read the aggregate line and ignore the extra guest counters.
        auto parsed = parse(
            "cpu 100 10 50 1000 20 5 5 10 999 999\n"
            "cpu0 50 5 25 500 10 2 3 5 0 0\n"
        );

        const std::array<unsigned long long, 8> expected{
            100, 10, 50, 1000, 20, 5, 5, 10
        };

        require(parsed.has_value(), "Valid CPU input was rejected");
        require(parsed->ticks == expected, "Incorrect CPU counters");

        const char* invalid_inputs[] = {
            "",
            "cpu0 1 2 3 4 5 6 7 8\n",
            "cpu 1 2 3\n",
            "cpu invalid 2 3 4 5 6 7 8\n",
            "cpu -1 2 3 4 5 6 7 8\n",
            "cpu 1 2 3 4 5 6 7 8x\n",
            "cpu 18446744073709551616 2 3 4 5 6 7 8\n"
        };

        for (const char* input : invalid_inputs) {
            require(!parse(input),
                    std::string("Invalid CPU input was accepted:\n")
                        + input);
        }

        // Counter order:
        // user, nice, system, idle, iowait, irq, softirq, steal
        const SystemCpuSnapshot baseline{{
            100, 10, 50, 1000, 20, 5, 5, 10
        }};

        // Busy increases by 50; idle increases by 50.
        auto mixed = baseline;
        mixed.ticks[0] += 40;
        mixed.ticks[2] += 10;
        mixed.ticks[3] += 50;

        require_percentage(calculate(baseline, mixed), 50.0,
                           "Half-busy interval should report 50 percent");

        // Only idle increases.
        auto idle = baseline;
        idle.ticks[3] += 100;

        require_percentage(calculate(baseline, idle), 0.0,
                           "Idle interval should report zero");

        // Only user execution increases.
        auto busy = baseline;
        busy.ticks[0] += 100;

        require_percentage(calculate(baseline, busy), 100.0,
                           "Fully busy interval should report 100 percent");

        // I/O wait and stolen time aren't busy under our definition.
        auto waiting = baseline;
        waiting.ticks[4] += 30;
        waiting.ticks[7] += 20;

        require_percentage(calculate(baseline, waiting), 0.0,
                            "Wait and steal time should not count as busy");

        require(!calculate(baseline, baseline),
                "Unchanged counters should produce no percentage");

        auto decreased = baseline;
        decreased.ticks[3] -= 1;

        require(!calculate(baseline, decreased),
                "Decreasing counters should be rejected");

        // Missing data should clear the saved baseline.
        SystemCpuSampler sampler;
        sampler.observe(baseline);

        require(!sampler.observe(std::nullopt),
                "Missing data should produce no percentage");

        require(!sampler.observe(mixed),
                "First reading after missing data should reset baseline");

        auto recovered = mixed;
        recovered.ticks[0] += 100;

        require_percentage(sampler.observe(recovered), 100.0,
                           "Sampling should recover after missing data");

        std::cout << "All system CPU tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
}

