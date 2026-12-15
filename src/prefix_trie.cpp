#include "prefix_trie.hpp"

#include <sstream>
#include <stdexcept>

namespace {
int bit(uint32_t addr, int depth) { return (addr >> (31 - depth)) & 1u; }
}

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

void PrefixTrie::insert(Prefix p, int next_hop) {
    Node* node = &root_;
    for (int d = 0; d < p.len; ++d) {
        auto& next = node->child[bit(p.addr, d)];
        if (!next) next = std::make_unique<Node>();
        node = next.get();
    }
    node->next_hop = next_hop;
}

bool PrefixTrie::erase(Prefix p) {
    Node* node = &root_;
    for (int d = 0; d < p.len; ++d) {
        node = node->child[bit(p.addr, d)].get();
        if (!node) return false;
    }
    bool existed = node->next_hop.has_value();
    node->next_hop.reset();
    return existed;
}

std::optional<int> PrefixTrie::lookup(uint32_t ip) const {
    const Node* node = &root_;
    std::optional<int> best = node->next_hop;
    for (int d = 0; d < 32; ++d) {
        node = node->child[bit(ip, d)].get();
        if (!node) break;
        if (node->next_hop) best = node->next_hop;  // a deeper match is a longer prefix
    }
    return best;
}
