#include "terminal_ui.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

void clamp_scroll_offset(std::size_t& offset,
                         std::size_t process_count,
                         TerminalSize size) {
    if (size.rows < 7 || size.columns < 65) {
        return;
    }

    const auto visible_rows =
        static_cast<std::size_t>(size.rows - 6);

    const std::size_t maximum_offset =
        process_count > visible_rows
            ? process_count - visible_rows
            : 0;

    offset = std::min(offset, maximum_offset);
}


void display_processes(const std::vector<ProcessInfo>& processes,
                       SortMode mode,
                       int refresh_count,
                       TerminalSize size,
                       std::size_t scroll_offset,
                       const FilterState& filter,
                       const std::optional<MemorySnapshot>& memory,
                       const std::optional<double>& system_cpu_percent) {
    std::cout << "\033[H";

    // Leave the last column unused to avoid automatic wrapping.
    const int width = std::max(0, size.columns - 1);

    const auto print_line = [width](std::string text,
                                    bool newline = true) {
        // Keep output to printable ASCII for predictable column widths.
        // This also prevents control characters from affecting the terminal.
        for (char& c: text) {
            const auto byte = static_cast<unsigned char>(c);

            if (byte < 32 || byte > 126) {
                c = '?';
            }
        }

        if (text.size() > static_cast<std::size_t>(width)) {
            text.resize(static_cast<std::size_t>(width));
        }

        std::cout << text << "\033[K";

        if (newline) {
            std::cout << '\n';
        }
    };

    if(size.rows < 7 || size.columns < 65) {
        print_line("Resize terminal: minimum 65 columns x 7 rows", false);
        std::cout << "\033[J";
        std::cout.flush();
        return;
    }

    std::ostringstream summary;
    summary << std::fixed << std::setprecision(1);

    summary << "CPU: ";

    if(system_cpu_percent) {
        summary << *system_cpu_percent << "%";
    } else {
        summary << "N/A";
    }

    summary << " | Mem: ";

    if(memory) {
        const auto used_kb =
            memory->total_kb - memory->available_kb;

        const double used_percent =
            100.0 *used_kb / memory->total_kb;

        summary << used_kb / 1024.0
                << "/" << memory->total_kb / 1024.0
                << " MiB (" << used_percent << "%)";
    } else {
        summary << "N/A";
    }

    print_line(summary.str());

    std::ostringstream header;
    header << std::left
           << std::setw(10) << "PID"
           << std::setw(25) << "NAME"
           << std::setw(10) << "CPU %"
           << std::setw(14) << "RSS (kB)"
           << "STATE";

    print_line(header.str());

    // Reserve space for the summary, header, blank line,
    // two footer lines, and bottom margin.
    const int max_processes = size.rows - 6;
    int displayed = 0;

    for (std::size_t index = scroll_offset;
         index < processes.size() && displayed <max_processes;
         ++index){

         const ProcessInfo& process = processes[index];

        const std::string display_name =
            process.name.size() > 24
                ? process.name.substr(0, 21) + "..."
                : process.name;

        std::string cpu_text = "N/A";

        if (process.has_cpu) {
            std::ostringstream formatted;
            formatted << std::fixed
                      << std::setprecision(1)
                      << process.cpu_percent;

            cpu_text = formatted.str();
        }

        std::ostringstream row;

        row  << std::left
             << std::setw(10) << process.pid
             << std::setw(25) << display_name
             << std::setw(10) << cpu_text
             << std::setw(14)
             << (process.has_rss
                          ? std::to_string(process.rss_kb)
                          : "N/A")
             << process.state;

        print_line(row.str());
        ++displayed;
    }

    print_line("");

    const std::size_t first_shown =
        displayed == 0 ? 0 : scroll_offset + 1;

    const std::size_t last_shown =
        displayed == 0
            ? 0
            : scroll_offset + static_cast<std::size_t>(displayed);

    // First footer line: status.
    std::ostringstream status_line;
    status_line << "Refresh #" << refresh_count
                << " | " << first_shown << "-" << last_shown
                << "/" << processes.size()
                << " | Sort: " << sort_mode_name(mode)
                << " | Filter: "
                << (filter.text.empty() ? "all" : filter.text);

    print_line(status_line.str());

    // Second footer line: commands or filter editing.
    if (filter.editing) {
        print_line(
            "/" + filter.draft + "_ | Enter:apply Esc:cancel",
            false);
    } else {
        print_line(
            "c/m/p:sort j/k:scroll /:filter x:clear q:quit",
            false);
    }

    std::cout << "\033[J";
    std::cout.flush();
}
