#pragma once

#include <optional>
#include <termios.h>

struct TerminalSize {
    int rows = 24;
    int columns = 80;
};

class TerminalSession {
public:
    TerminalSession();
    ~TerminalSession();

    TerminalSession(const TerminalSession&) = delete;
    TerminalSession& operator=(const TerminalSession&) = delete;

    std::optional<char> read_key(int timeout_ms);

    TerminalSize size() const;

    void suspend();
 
private:
    void activate();
    void restore() noexcept;

    termios original_{};
    bool active_ = false;
};
