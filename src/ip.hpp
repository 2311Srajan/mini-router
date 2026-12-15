// IPv4 addresses and prefixes as text.
#pragma once
#include <cstdint>
#include <string>

struct Prefix {
    uint32_t addr = 0;
    int len = 0;
};

uint32_t parse_ip(const std::string& text);      // "10.0.1.7"; throws std::invalid_argument
Prefix parse_prefix(const std::string& text);    // "10.0.1.0/24"; host bits are cleared
std::string to_string(const Prefix& p);
