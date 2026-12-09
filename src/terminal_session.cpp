#include "terminal_session.h"

#include <cerrno>
#include <poll.h>
#include <stdexcept>
#include <unistd.h>
#include <sys/ioctl.h>
#include <iostream>
#include <csignal>

TerminalSession::TerminalSession() {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        throw std::runtime_error("An interactive terminal is required");
    }

    if (tcgetattr(STDIN_FILENO, &original_) == -1) {
        throw std::runtime_error("Could not read terminal settings");
    }

    activate();

}

TerminalSession::~TerminalSession() {
    restore();
}

void TerminalSession::activate() {
    if (active_) {
        return;
    }

    termios settings = original_;

    settings.c_lflag &= ~(ICANON | ECHO);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;

    while (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) {
        if (errno != EINTR) {
            throw std::runtime_error(
                "Could not configure terminal input");
        }
    }

    active_ = true;

    try {
        std::cout << "\033[?1049h"  // Enter alternate screen.
                  << "\033[?25l"    // Hide cursor.
                  << std::flush;
    } catch (...) {
        // A failed constructor would not run our destructor.
        restore();
        throw;
    }
}

void TerminalSession::restore() noexcept {
    if (!active_) {
        return;
    }

    while (tcsetattr(STDIN_FILENO, TCSANOW, &original_) == -1) {
        if(errno != EINTR) {
            break;
        }
    }

    try {
        std::cout << "\033[?1049l"  // Leave alternate screen.
                  << "\033[?25h"    // Show cursor.
                  << std::flush;
    } catch (...) {
        // Cleanup is best effort and must not throw.
    }

    active_ = false;
}

void TerminalSession::suspend() {
    restore();

    // Stop only after restoring the shell's terminal state.
    if (std::raise(SIGSTOP) != 0) {
        throw std::runtime_error("Could not suspend the monitor");
    }

    // Execution continues here after the process is resumed.
    // If resumed with "bg", wait until brought to the foreground.
    while (true) {
        const auto foreground = tcgetpgrp(STDIN_FILENO);

        if (foreground == -1) {
            if (errno == EINTR) {
                continue;
            }

            throw std::runtime_error(
                "Could not check terminal foreground process group");
        }

        if (foreground == getpgrp()) {
            break;
        }

        if (std::raise(SIGTTIN) != 0) {
            throw std::runtime_error(
                "Could not wait for foreground terminal access");
        }
    }

    activate();
}

std::optional<char> TerminalSession::read_key(int timeout_ms) {
    pollfd input{};
    input.fd = STDIN_FILENO;
    input.events = POLLIN;

    const int ready = poll(&input, 1, timeout_ms);

    if (ready == 0) {
        return std::nullopt;
    }

    if (ready == -1) {
        if (errno == EINTR) {
            return  std::nullopt;
        }

        throw std::runtime_error("Could not wait for keyboard input");
    }

    if (input.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        throw std::runtime_error("Terminal input disconnected");
    }

    if (!(input.revents & POLLIN)) {
        return std::nullopt;
    }

    char key;
    const auto count = read(STDIN_FILENO, &key, 1);

    if (count == 1) {
        return key;
    }

    if (count == -1 && errno == EINTR) {
        return std::nullopt;
    }

    throw std::runtime_error("Could not read keyboard input");
}

TerminalSize TerminalSession::size() const {
    winsize window{};

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) ==  -1 ||
        window.ws_row == 0 ||
        window.ws_col == 0) {
        return TerminalSize{};
    }

    return TerminalSize{
        static_cast<int>(window.ws_row),
        static_cast<int>(window.ws_col)
    };
}
