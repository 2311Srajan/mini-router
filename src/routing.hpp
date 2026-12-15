// Two ways to compute routes:
//   link state (the idea behind OSPF and IS-IS): every router knows the whole map and runs Dijkstra
//   distance vector (the idea behind RIP): every router only knows what its neighbours tell it
#pragma once
#include <cstdint>
#include <map>

using RouterId = int;
using Neighbours = std::map<RouterId, int>;  // neighbour -> link cost

// Link State Advertisement: "I am origin, these are my links". A higher seq replaces a lower one.
struct Lsa {
    RouterId origin = 0;
    uint64_t seq = 0;
    Neighbours links;
};
using Lsdb = std::map<RouterId, Lsa>;  // link state database

struct Route {
    int cost = 0;
    RouterId next_hop = 0;
    bool operator==(const Route& o) const { return cost == o.cost && next_hop == o.next_hop; }
};
using RouteTable = std::map<RouterId, Route>;

// Shortest paths from self. A link counts only if both ends advertise it, so a stale LSA from a
// router that was cut off cannot attract traffic. Equal costs: the lowest next hop id wins.
RouteTable shortest_paths(const Lsdb& db, RouterId self);

struct RipResult {
    std::map<RouterId, RouteTable> tables;
    int rounds = 0;
};
constexpr int kRipInfinity = 16;  // RIP treats 16 hops as unreachable

// Hop-count distance vector with split horizon and poisoned reverse, run in rounds until nothing changes.
// Pass the tables from an earlier run to see how the network reacts to a topology change.
RipResult run_rip(const std::map<RouterId, Neighbours>& topology, std::map<RouterId, RouteTable> tables = {});
