#pragma once

#include <charconv>
#include <istream>
#include <string>
#include <system_error>

inline bool read_unsigned(
    std::istream& input,
    unsigned long long& value) {

    std::string token;

    if (!(input >> token)) {
        return false;
    }

    unsigned long long parsed = 0;

    const char* begin = token.data();
    const char* end = begin + token.size();

    const auto result = std::from_chars(begin, end, parsed);

    if (result.ec != std::errc{} || result.ptr != end) {
        return false;
    }

    value = parsed;
    return true;
}
