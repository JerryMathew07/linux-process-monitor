#pragma once

#include <optional>
#include <termios.h>

class TerminalSession {
public:
    TerminalSession();
    ~TerminalSession();

    TerminalSession(const TerminalSession&) = delete;
    TerminalSession& operator=(const TerminalSession&) = delete;

    std::optional<char> read_key(int timeout_ms);

private:
    termios original_{};
};
