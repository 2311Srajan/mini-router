#include <functional>
#include <iostream>
#include <random>
#include <vector>

#include "../src/network.hpp"
#include "../src/prefix_trie.hpp"

#define CHECK(x) \
    do { if (!(x)) throw std::runtime_error(std::string("line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static bool throws(const std::function<void()>& f) {
    try { f(); } catch (const std::invalid_argument&) { return true; }
    return false;
}

static void longest_prefix_wins() {
    PrefixTrie t;
    t.insert(parse_prefix("0.0.0.0/0"), 1);
    t.insert(parse_prefix("10.0.0.0/8"), 2);
    t.insert(parse_prefix("10.1.0.0/16"), 3);
    t.insert(parse_prefix("10.1.2.3/32"), 4);
    CHECK(t.lookup(parse_ip("10.1.2.3")) == 4);
    CHECK(t.lookup(parse_ip("10.1.9.9")) == 3);
    CHECK(t.lookup(parse_ip("10.9.9.9")) == 2);
    CHECK(t.lookup(parse_ip("8.8.8.8")) == 1);
    CHECK(t.erase(parse_prefix("10.1.0.0/16")) && !t.erase(parse_prefix("10.1.0.0/16")));
    CHECK(t.lookup(parse_ip("10.1.9.9")) == 2);
}

static void trie_matches_linear_scan() {
    std::mt19937 rng(7);
    PrefixTrie t;
    std::map<std::pair<uint32_t, int>, int> routes;
    for (int i = 0; i < 5000; ++i) {
        int len = rng() % 33;
        uint32_t addr = len ? static_cast<uint32_t>(rng()) & (~uint32_t{0} << (32 - len)) : 0;
        t.insert({addr, len}, i);
        routes[{addr, len}] = i;
    }
    for (int i = 0; i < 2000; ++i) {
        uint32_t ip = rng();
        std::optional<int> want;
        int best = -1;
        for (auto& [key, hop] : routes) {
            auto [addr, len] = key;
            uint32_t mask = len ? ~uint32_t{0} << (32 - len) : 0;
            if ((ip & mask) == addr && len > best) best = len, want = hop;
        }
        CHECK(t.lookup(ip) == want);
    }
}

static void bad_addresses_are_rejected() {
    for (auto s : {"10.0.0", "10.0.0.256", "10.0.0.1x", "a.b.c.d", ""}) CHECK(throws([&] { parse_ip(s); }));
    for (auto s : {"10.0.0.0", "10.0.0.0/33", "10.0.0.0/-1", "10.0.0.0/8x"}) CHECK(throws([&] { parse_prefix(s); }));
    CHECK(to_string(parse_prefix("10.1.2.3/8")) == "10.0.0.0/8");
}

static void square(Network& n) {
    for (int i = 1; i <= 4; ++i) n.add_router(i);
    n.set_link(1, 2, 1), n.set_link(2, 3, 1), n.set_link(3, 4, 1), n.set_link(4, 1, 5), n.set_link(1, 3, 10);
    n.wait_converged();
}

static void cheapest_path_is_chosen() {
    Network n;
    square(n);
    CHECK((n.routes(1) == RouteTable{{2, {1, 2}}, {3, {2, 2}}, {4, {3, 2}}}));
}

static void failure_reroutes_and_recovery_restores() {
    Network n;
    square(n);
    auto before = n.routes(1);
    n.remove_link(2, 3);
    n.wait_converged();
    CHECK((n.routes(1) == RouteTable{{2, {1, 2}}, {3, {6, 4}}, {4, {5, 4}}}));
    n.set_link(2, 3, 1);
    n.wait_converged();
    CHECK(n.routes(1) == before);
}

static void partition_removes_routes_and_heals() {
    Network n;
    for (int i = 1; i <= 4; ++i) n.add_router(i);
    n.set_link(1, 2, 1), n.set_link(2, 3, 1), n.set_link(3, 4, 1);
    n.wait_converged();
    n.remove_link(2, 3);
    n.wait_converged();
    CHECK((n.routes(1) == RouteTable{{2, {1, 2}}}));
    n.set_link(3, 4, 7);  // changes while routers 1 and 2 cannot hear about it
    n.wait_converged();
    n.set_link(2, 3, 1);
    n.wait_converged();
    CHECK((n.routes(1).at(4) == Route{9, 2}));
}

// Random networks with failures: every router must hold the same database, and every cost must equal
// Floyd-Warshall, a different shortest-path algorithm.
static void random_networks_match_floyd_warshall() {
    std::mt19937 rng(42);
    for (int trial = 0; trial < 20; ++trial) {
        const int size = 12, inf = 1'000'000;
        Network n;
        std::map<std::pair<int, int>, int> links;
        for (int i = 0; i < size; ++i) n.add_router(i);
        for (int i = 0; i < 40; ++i) {
            int a = rng() % size, b = rng() % size;
            if (a == b) continue;
            std::pair key{std::min(a, b), std::max(a, b)};
            if (links.count(key) && rng() % 2) {
                n.remove_link(a, b);
                links.erase(key);
            } else {
                links[key] = 1 + rng() % 20;
                n.set_link(a, b, links[key]);
            }
        }
        n.wait_converged();
        std::vector d(size, std::vector(size, inf));
        for (int i = 0; i < size; ++i) d[i][i] = 0;
        for (auto& [k, c] : links) d[k.first][k.second] = d[k.second][k.first] = c;
        for (int k = 0; k < size; ++k)
            for (int i = 0; i < size; ++i)
                for (int j = 0; j < size; ++j) d[i][j] = std::min(d[i][j], d[i][k] + d[k][j]);
        for (int i = 0; i < size; ++i) {
            auto r = n.routes(i);
            for (int j = 0; j < size; ++j) {
                if (i == j) continue;
                CHECK(r.count(j) == (d[i][j] < inf));
                if (r.count(j)) CHECK(r.at(j).cost == d[i][j]);
            }
        }
    }
}

static void rip_counts_hops_and_stops_at_16() {
    std::map<RouterId, Neighbours> line;
    for (int i = 0; i < 17; ++i) line[i][i + 1] = line[i + 1][i] = 1;
    auto r = run_rip(line);
    CHECK((r.tables.at(0).at(15) == Route{15, 1}));
    CHECK(!r.tables.at(0).count(16));  // 16 hops means unreachable
}

static void rip_drops_routes_after_a_failure() {
    std::map<RouterId, Neighbours> t{{1, {{2, 1}}}, {2, {{1, 1}, {3, 1}}}, {3, {{2, 1}}}};
    auto r = run_rip(t);
    CHECK((r.tables.at(1).at(3) == Route{2, 2}));
    t[2].erase(3), t[3].erase(2);
    r = run_rip(t, r.tables);
    CHECK(!r.tables.at(1).count(3) && r.tables.at(1).count(2) && r.tables.at(3).empty());
    CHECK(r.rounds <= 4);  // poisoned reverse avoids counting to infinity here
}

int main() {
    std::vector<std::pair<const char*, void (*)()>> tests = {
        {"longest prefix wins", longest_prefix_wins},
        {"trie matches a linear scan (5,000 prefixes)", trie_matches_linear_scan},
        {"bad addresses are rejected", bad_addresses_are_rejected},
        {"cheapest path is chosen", cheapest_path_is_chosen},
        {"failure reroutes, recovery restores", failure_reroutes_and_recovery_restores},
        {"partition removes routes, then heals", partition_removes_routes_and_heals},
        {"20 random networks match Floyd-Warshall", random_networks_match_floyd_warshall},
        {"RIP counts hops and stops at 16", rip_counts_hops_and_stops_at_16},
        {"RIP drops routes after a failure", rip_drops_routes_after_a_failure},
    };
    int failed = 0;
    for (auto& [name, test] : tests) {
        try {
            test();
            std::cout << "ok    " << name << '\n';
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "FAIL  " << name << ": " << e.what() << '\n';
        }
    }
    std::cout << tests.size() - failed << '/' << tests.size() << " passed\n";
    return failed != 0;
}
