#include "prefix_trie.hpp"

namespace {
int bit(uint32_t addr, int depth) { return (addr >> (31 - depth)) & 1u; }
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
