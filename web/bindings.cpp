// Browser demo: exposes the same routing.cpp and prefix_trie.cpp as the command-line program.
// Browsers limit threads, so this skips network.cpp: it builds the link-state database directly,
// in the state that flooding ends in.
#include "../src/prefix_trie.hpp"
#include "../src/routing.hpp"

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))

static Lsdb db;
static RouteTable table;

EXPORT(reset) void reset(int routers) {
    db.clear();
    for (int i = 1; i <= routers; ++i) db[i] = Lsa{i, 0, {}};
}

// cost 0 removes the link
EXPORT(set_link) void set_link(int a, int b, int cost) {
    for (auto [from, to] : {std::pair{a, b}, std::pair{b, a}}) {
        if (cost > 0) db[from].links[to] = cost;
        else db[from].links.erase(to);
        ++db[from].seq;
    }
}

// mode 0: link state, mode 1: RIP. Returns the number of reachable routers.
EXPORT(compute) int compute(int self, int mode) {
    if (mode == 0) {
        table = shortest_paths(db, self);
    } else {
        std::map<RouterId, Neighbours> topology;
        for (auto& [id, lsa] : db) topology[id] = lsa.links;
        table = run_rip(topology).tables[self];
    }
    return static_cast<int>(table.size());
}

EXPORT(cost_to) int cost_to(int dest) { return table.count(dest) ? table[dest].cost : -1; }
EXPORT(hop_to) int hop_to(int dest) { return table.count(dest) ? table[dest].next_hop : -1; }

// Router n owns 10.0.n.0/24. Returns the next hop, self if directly connected, or -1 for no route.
EXPORT(lookup) int lookup(int self, uint32_t ip) {
    auto prefix = [](int n) { return Prefix{(10u << 24) | (static_cast<uint32_t>(n) << 8), 24}; };
    PrefixTrie fib;
    fib.insert(prefix(self), self);
    for (auto& [dest, route] : table) fib.insert(prefix(dest), route.next_hop);
    return fib.lookup(ip).value_or(-1);
}
