#include "ip.hpp"

#include <sstream>
#include <stdexcept>

uint32_t parse_ip(const std::string& text) {
    std::istringstream in(text);
    uint32_t ip = 0;
    for (int i = 0; i < 4; ++i) {
        int octet = -1;
        if (i > 0 && in.get() != '.') throw std::invalid_argument("bad IPv4 address: " + text);
        if (!(in >> octet) || octet < 0 || octet > 255) throw std::invalid_argument("bad IPv4 address: " + text);
        ip = (ip << 8) | static_cast<uint32_t>(octet);
    }
    if (in.peek() != std::istringstream::traits_type::eof()) throw std::invalid_argument("bad IPv4 address: " + text);
    return ip;
}

Prefix parse_prefix(const std::string& text) {
    auto slash = text.find('/');
    if (slash == std::string::npos) throw std::invalid_argument("missing /length: " + text);
    std::istringstream in(text.substr(slash + 1));
    int len = -1;
    if (!(in >> len) || len < 0 || len > 32 || in.peek() != std::istringstream::traits_type::eof())
        throw std::invalid_argument("bad prefix length: " + text);
    // A shift by 32 is undefined behaviour in C++, so /0 is handled on its own.
    uint32_t mask = len == 0 ? 0 : ~uint32_t{0} << (32 - len);
    return {parse_ip(text.substr(0, slash)) & mask, len};
}

std::string to_string(const Prefix& p) {
    std::ostringstream out;
    out << (p.addr >> 24) << '.' << ((p.addr >> 16) & 255) << '.' << ((p.addr >> 8) & 255) << '.' << (p.addr & 255)
        << '/' << p.len;
    return out.str();
}
