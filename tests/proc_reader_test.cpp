#include "proc_reader.h"

#include <exception>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

void require(bool condition, const std::string& message) {
    if(!condition) {
        throw std::runtime_error(message);
    }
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

        std::cout<<"All process status parser tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() <<'\n';
        return 1;
    }
}

