#include "routing.hpp"
#include <algorithm>
#include <functional>
#include <iterator>

#include <queue>
#include <tuple>
#include <vector>

RouteTable shortest_paths(const Lsdb& db, RouterId self) {
    RouteTable done;
    // (cost, next hop, router): the smallest cost comes out first, then the lowest next hop
    using Entry = std::tuple<int, RouterId, RouterId>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    queue.emplace(0, self, self);

    while (!queue.empty()) {
        auto [cost, hop, router] = queue.top();
        queue.pop();
        if (!done.emplace(router, Route{cost, hop}).second) continue;  // already settled by a better path
        auto lsa = db.find(router);
        if (lsa == db.end()) continue;
        for (auto [neighbour, link_cost] : lsa->second.links) {
            auto other = db.find(neighbour);
            if (done.count(neighbour) || other == db.end() || !other->second.links.count(router)) continue;
            queue.emplace(cost + link_cost, router == self ? neighbour : hop, neighbour);
        }
    }
    done.erase(self);
    return done;
}

RipResult run_rip(const std::map<RouterId, Neighbours>& topology, std::map<RouterId, RouteTable> tables) {
    for (auto& [id, links] : topology) tables[id][id] = {0, id};

    RipResult result;
    for (bool changed = true; changed; ++result.rounds) {
        changed = false;
        const auto before = tables;  // everyone sends the table it had at the start of the round
        for (auto& [id, links] : topology) {
            RouteTable& mine = tables[id];
            // A route through a neighbour we no longer have is dead.
            for (auto& [dest, route] : mine)
                if (dest != id && !links.count(route.next_hop) && route.cost < kRipInfinity) {
                    route.cost = kRipInfinity;
                    changed = true;
                }
            for (auto& [neighbour, link_cost] : links) {
                for (auto& [dest, theirs] : before.at(neighbour)) {
                    if (dest == id) continue;
                    // Poisoned reverse: a neighbour advertises routes it learned from us as unreachable.
                    int advertised = theirs.next_hop == id ? kRipInfinity : theirs.cost;
                    int cost = std::min(advertised + 1, kRipInfinity);
                    auto it = mine.find(dest);
                    bool from_current_hop = it != mine.end() && it->second.next_hop == neighbour;
                    // The current next hop is always believed, even when its news is worse.
                    if (it == mine.end() ? cost < kRipInfinity
                                         : (from_current_hop ? cost != it->second.cost : cost < it->second.cost)) {
                        mine[dest] = {cost, neighbour};
                        changed = true;
                    }
                }
            }
        }
    }
    for (auto& [id, table] : tables) {
        table.erase(id);
        for (auto it = table.begin(); it != table.end();)
            it = it->second.cost >= kRipInfinity ? table.erase(it) : std::next(it);
    }
    result.tables = std::move(tables);
    return result;
}
