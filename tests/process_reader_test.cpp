#include "process_reader.h"

#include <exception>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <ios>
#include <limits>

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::optional<CpuSample> parse_cpu(const std::string& text) {
    std::istringstream input(text);
    return parse_cpu_sample(input);
}

std::optional<ProcessStatus> parse(const std::string& text) {
    std::istringstream input(text);
    return parse_process_status(input);
}

int main() {
    try {
        // Valid input: preserve spaces in the name and state.
        auto status = parse(
            "Name:\tmy worker\n"
            "Pid:\t42\n"
            "State:\tS (sleeping)\n"
            "VmRSS:\t16388 kB\n"
        );

        require(status.has_value(), "Valid input was rejected");
        require(status->name == "my worker", "Incorrect process name");
        require(status->state == "S (sleeping)", "Incorrect state");
        require(status->has_rss, "RSS should be available");
        require(status->rss_kb == 16388, "Incorrect RSS value");

        //RSS is optional, for example for kernel threads.
        status = parse(
            "Name:\tworker\n"
            "State:\tI (idle)\n"
        );

        require(status.has_value(), "Missing RSS should be accepted");
        require(!status->has_rss, "Missing RSS should be unavailable");

        //Zero is a valid value, not missing data.
        status = parse(
            "Name:\tworker\n"
            "State:\tS (sleeping)\n"
            "VmRSS:\t0 kB\n"
        );

        require(status.has_value(), "Zero RSS input was rejected");
        require(status->has_rss && status->rss_kb == 0,
                "Zero RSS should be available");

        // Required fields must exist.
        require(!parse("State:\tS (sleeping)\n"),
                "Missing name should be rejected");

        require(!parse("Name:\tworker\n"),
                "Missing state should be rejected");

        require(!parse(""), "Empty input should be rejected");

        // Invalid RSS should leave memory unavailable.
        for (const char* rss: {"invalid kB", "-10 kB", "100 MB"}) {
            const std::string text =
                std::string("Name:\tworker\nState:\tS (sleeping)\nVmRSS:\t")
                + rss + "\n";

            status = parse(text);

            require(status.has_value(),
                    "Invalid RSS should not discard the process");

            require(!status->has_rss,
                    std::string("Invalid RSS was accepted: ") + rss);
        }

        // The final line doesn't need a trailing newline.
        status = parse("Name:\tworker\nState:\tR (running)");

        require(status.has_value(),
                "Input without a trailing newline should be accepted");

        // Fields after the process name:
        // 3-13: state and ten fields we skip
        // 14-15: user and system, CPU ticks
        // 16-21: six fields we skip
        // 22: process start time

        const std::string cpu_fields =
            " S 0 0 0 0 0 0 0 0 0 0 "
            "120 30 "
            "0 0 0 0 0 0 "
            "500";

        auto sample = parse_cpu("42 (worker)" + cpu_fields);

        require(sample.has_value(), "Valid CPU sample was rejected");
        require(sample->ticks == 150,
                "CPU ticks should equal user plus system ticks");
        require(sample->start_ticks == 500,
                "Incorrect process start time");

        // Spaces, parentheses, and newlines belong to the name.
        const char* names[] = {
            "my worker",
            "worker (child)",
            "worker)name",
            "worker\nname"
        };

        for (const char* name : names) {
            sample = parse_cpu(
                std::string("42 (") + name + ")" + cpu_fields);

            require(sample.has_value(),
                    "Unusual process name should be accepted");

            require(sample->ticks == 150 &&
                        sample->start_ticks == 500,
                    "Process name should not shift the CPU fields");
        }

        // Later fields must not affect the values we extract.
        sample = parse_cpu(
            "42 (worker)" + cpu_fields + " 999 888\n");

        require(sample.has_value() &&
                    sample->ticks == 150 &&
                    sample->start_ticks == 500,
                "Fields after start time should be ignored");

        const char* invalid_cpu_inputs[] = {
            "",
            "42 (worker",             // Missing closing parenthesis.
            "42 (worker) S 0 0",      // Missing required fields.

            // Field 14 is not numeric.
            "42 (worker) S 0 0 0 0 0 0 0 0 0 0 "
            "invalid 30 0 0 0 0 0 0 500",

            // Field 22 is missing.
            "42 (worker) S 0 0 0 0 0 0 0 0 0 0 "
            "120 30 0 0 0 0 0 0"
        };

        for (const char* text : invalid_cpu_inputs) {
            require(!parse_cpu(text),
                    "Malformed CPU sample should be rejected");
        }

        std::istringstream broken_cpu_input;
        broken_cpu_input.setstate(std::ios::badbit);

        require(!parse_cpu_sample(broken_cpu_input),
                "Failed CPU input stream should be rejected");

        //Construct a stat record with configurable CPU fields.
        const auto make_cpu_record = [](
            const std::string& user,
            const std::string& system,
            const std::string& start) {

            return std::string("42 (worker) S 0 0 0 0 0 0 0 0 0 0 ")
                + user + " " + system
                + " 0 0 0 0 0 0 " + start;
        };

        const auto maximum =
            std::numeric_limits<unsigned long long>::max();

        const std::string maximum_text = std::to_string(maximum);

        const std::string invalid_counters[] = {
            "-1",                 // Negative value.
            "+1",                 // Explicit sign is not accepted.
            "123x",               // Trailing nonnumeric characters.
            maximum_text + "0"    // Larger than the type can represent.
        };

        for (const std::string& token : invalid_counters) {
            require(
                !parse_cpu(make_cpu_record(token, "0", "500")),
                "Invalid user CPU counter was accepted: " + token);

            require(
                !parse_cpu(make_cpu_record("0", token, "500")),
                "Invalid system CPU counter was accepted: " + token);

            require(
                !parse_cpu(make_cpu_record("0", "0", token)),
                "Invalid process start time was accepted: " + token);
        }

        // Individually valid counters must not overflow when added.
        require(
            !parse_cpu(make_cpu_record(maximum_text, "1", "500")),
            "Overflowing CPU counter sum was accepted");

        // The maximum representable value itself is valid.
        const auto boundary =
            parse_cpu(make_cpu_record(maximum_text, "0", maximum_text));

        require(
            boundary.has_value() &&
                boundary->ticks == maximum &&
                boundary->start_ticks == maximum,
            "Valid maximum counter values were rejected");

        // Zero remains valid.
        const auto zero =
            parse_cpu(make_cpu_record("0", "0", "0"));

        require(
            zero.has_value() &&
                zero->ticks == 0 &&
                zero->start_ticks == 0,
            "Valid zero counter values were rejected");

        std::cout<<"All process reader tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
}

