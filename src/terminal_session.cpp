#include "terminal_session.h"

#include <cerrno>
#include <poll.h>
#include <stdexcept>
#include <unistd.h>
#include <sys/ioctl.h>
#include <iostream>

TerminalSession::TerminalSession() {
    if (tcgetattr(STDIN_FILENO, &original_) == -1) {
        throw std::runtime_error("Could not read terminal settings");
    }

    termios settings = original_;

    // Receive individual characters and don't echo them.
    settings.c_lflag &= ~(ICANON | ECHO);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) {
        throw std::runtime_error("Could not configure terminal input");
    }

    // Preserve the shell screen and hide the cursor while monitoring.
    std::cout << "\033[?1049h\033[?25l" << std::flush;
}

TerminalSession::~TerminalSession() {
    // Restore keyboard settings
    while (tcsetattr(STDIN_FILENO, TCSANOW, &original_) == -1) {
        if (errno != EINTR) {
            break;
        }
    }

    // Cleanup must not throw, even if stream exceptions are enabled.
    try {
        std::cout << "\033[?1049l[\033[?25h" << std::flush;
    } catch (...) {
        // Terminal restoration is best effort during destruction.
    }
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

    if(!(input.revents & POLLIN)) {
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
