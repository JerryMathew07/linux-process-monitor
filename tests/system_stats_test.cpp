#include "system_stats.h"

#include <exception>
#include <ios>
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

std::optional<MemorySnapshot> parse(const std::string& text) {
    std::istringstream input(text);
    return parse_system_memory(input);
}

int main() {
    try {
        // Valid input, with unrelated fields and a different field order.
        auto memory = parse(
            "MemAvailable: 1024000 kB\n"
            "Buffers: 50000 kB\n"
            "MemTotal: 4096000 kB\n"
        );

        require(memory.has_value(), "Valid memory input was rejected");
        require(memory->total_kb == 4096000, "Incorrect total memory");
        require(memory->available_kb == 1024000,
                "Incorrect available memory");

        // Zero available memory is valid.
        memory = parse(
            "MemTotal: 1000 kB\n"
            "MemAvailable: 0 kB\n"
        );

        require(memory.has_value(), "Zero available memory was rejected");
        require(memory->available_kb == 0,
                "Zero available memory was parsed incorrectly");

        // All memory available is also valid.
        // Deliberately omit the final newline.
        memory = parse(
            "MemTotal: 1000 kB\n"
            "MemAvailable: 1000 kB"
        );

        require(memory.has_value(), "Fully available memory was rejected");
        require(memory->total_kb == memory->available_kb,
                "Equal memory values were parsed incorrectly");

        const char* invalid_inputs[] = {
            "",

            // Missing required fields.
            "MemTotal: 1000 kB\n",
            "MemAvailable: 500 kB\n",

            // Total must be positive.
            "MemTotal: 0 kB\nMemAvailable: 0 kB\n",

            // Available cannot exceed total.
            "MemTotal: 1000 kB\nMemAvailable: 1001 kB\n",

            // Values cannot be negative.
            "MemTotal: -1000 kB\nMemAvailable: 1001 kB\n",

            // Values cannot be negative.
            "MemTotal: -1000 kB\nMemAvailable: 500 kB\n",
            "MemTotal: 1000 kB\nMemAvailable: -1 kB\n",

            // Reject malformed values and incorrect units.
            "MemTotal: invalid kB\nMemAvailable: 500 kB\n",
            "MemTotal: 1000 kB\nMemAvailable: invalid kB\n",
            "MemTotal: 1000 MB\nMemAvailable: 500 kB\n",
            "MemTotal: 1000 kB\nMemAvailable: 500 MB\n"
        };

        for (const char* input : invalid_inputs) {
            require(!parse(input),
                    std::string("Invalid input was accepted:\n") + input);
        }

        // A failed input stream must not produce a valid snapshot.
        std::istringstream broken_input;
        broken_input.setstate(std::ios::badbit);

        require(!parse_system_memory(broken_input),
                "Failed input stream should be rejected");

        std::cout << "All system memory parser tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
}
