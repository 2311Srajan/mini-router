// Longest-prefix match for IPv4, as a binary trie: one level per address bit.
// insert, erase and lookup each visit at most 32 nodes, however many routes are stored.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "ip.hpp"

class PrefixTrie {
public:
    void insert(Prefix p, int next_hop);
    bool erase(Prefix p);
    std::optional<int> lookup(uint32_t ip) const;

private:
    struct Node {
        std::array<std::unique_ptr<Node>, 2> child;
        std::optional<int> next_hop;
    };
    Node root_;
};
