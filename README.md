# Linux Process Monitor

[![Build and Test](https://github.com/JerryMathew07/linux-process-monitor/actions/workflows/ci.yml/badge.svg)](https://github.com/JerryMathew07/linux-process-monitor/actions/workflows/ci.yml)

A single-threaded terminal process monitor written in C++17.
It reads Linux `/proc` files to display process information,
CPU usage, and memory usage without external monitoring libraries.

## Screenshot

![Linux Process Monitor showing CPU usage, resident memory, and process states](docs/monitor.png)

## Features

- Process listing with PID, name, state, CPU usage, and resident memory.
- System-wide CPU and memory summaries.
- Automatic refresh with a target interval of one second.
- Sorting by CPU usage, memory usage, or PID.
- Case-sensitive process-name filtering.
- Scrolling and a layout that adjusts to terminal dimensions.
- Alternate-screen display and terminal restoration on normal exit.
- Ctrl+Z suspension and foreground resumption with `fg`.
- Automated parser, sampler, sorting, and filtering tests.
- GitHub Actions build and test workflow.

## Requirements

- Linux with `/proc` mounted.
- A C++17 compiler and standard library with filesystem support.
- CMake 3.20 or newer.
- A build tool such as Make.
- An interactive terminal supporting xterm-style escape sequences.
- At least 65 columns and 7 rows; a wider terminal shows more detail.

On Ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake git
```

## Build and run

```bash
git clone https://github.com/JerryMathew07/linux-process-monitor.git
cd linux-process-monitor

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel 2

./build/monitor
```

Run the monitor in a foreground terminal. It is not intended for
redirected output or unattended background execution.

## Controls

| Key | Action |
|---|---|
| `c` | Sort by CPU usage, highest first |
| `m` | Sort by resident memory, highest first |
| `p` | Sort by PID, lowest first |
| `j` | Scroll down |
| `k` | Scroll up |
| `/` | Begin editing the name filter |
| Enter | Apply the filter |
| Esc | Cancel filter editing |
| Backspace | Remove the last character while editing |
| `x` | Clear the applied filter |
| `q` | Quit |
| Ctrl+C | Quit |
| Ctrl+Z | Suspend and return to the shell |

While editing a filter, printable keys become filter text rather than
commands. Filters match substrings and are case-sensitive.

After suspending, enter this command in the shell:

```bash
fg
```

CPU sampling history is reset when the monitor resumes.

## Understanding the metrics

### Process CPU usage

CPU usage is calculated from changes in user and system CPU ticks in
`/proc/<pid>/stat`, divided by elapsed time.

- 100% represents one fully occupied CPU core.
- A multithreaded process can exceed 100%.
- The first sample displays `N/A` because no previous sample exists.
- Process start times help detect PID reuse.

The monitor itself uses one thread.

### System CPU usage

The summary uses changes in aggregate counters from `/proc/stat`.

Its percentage represents utilization across all CPUs. The busy-time
calculation excludes idle, I/O wait, and stolen time.

Consequently, process CPU percentages and the system CPU percentage
use different scales.

### Memory

- Process RSS comes from `VmRSS` in `/proc/<pid>/status`.
- Missing RSS is displayed as `N/A`, rather than zero.
- System used memory is calculated as `MemTotal - MemAvailable`
  from `/proc/meminfo`.
- The system memory summary is displayed in MiB.

Process RSS includes shared resident pages, so adding all process RSS
values does not give total system memory usage.

## Design

The main loop collects a sample, filters and sorts the process list,
renders it, and waits for keyboard input until the next refresh deadline.

`poll()` allows input handling and timed refreshes on the same thread.

| Component | Responsibility |
|---|---|
| `process_reader` | Read and parse per-process status and CPU data |
| `process_collector` | Enumerate processes and assemble records |
| `cpu_sampler` | Calculate per-process and system CPU usage between samples |
| `system_stats` | Read and parse system memory and aggregate CPU counters |
| `process_sort` | Order process records |
| `process_filter` | Match process names |
| `terminal_session` | Manage keyboard settings, screen state, and suspension |
| `terminal_ui` | Render the table, summaries, and controls |
| `main.cpp` | Coordinate refreshes, input, and signal requests |

## Tests

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Tests cover:

- Process status and CPU field parsing.
- Names containing spaces, parentheses, and newlines in CPU input.
- Missing and malformed input cases.
- CPU sampling, PID reuse, and missing sampling history.
- System memory parsing and aggregate CPU calculations.
- Sorting, tie-breaking, unavailable values, and name filtering.

GitHub Actions builds the project and runs the tests on Ubuntu 24.04.

Interactive terminal behavior requires manual checks, including resizing,
quitting, suspension, and resumption.

## Limitations

- Linux only; the implementation depends on `/proc` and POSIX APIs.
- Process information is sampled sequentially, not as an atomic snapshot.
- Processes may exit or become inaccessible during collection.
- CPU and memory readings are sampled estimates.
- Displayed text is restricted to printable ASCII; other bytes become `?`.
- Filters support up to 32 printable ASCII characters.
- Use `j` and `k` for navigation; arrow-key sequences are not supported.
- Terminal cleanup is best effort and cannot run after SIGKILL.
