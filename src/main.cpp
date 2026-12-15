// mini-router <topology file>: loads routers, prefixes and links, then reads commands.
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "network.hpp"
#include "prefix_trie.hpp"

namespace {
const char* kHelp =
    "commands: route <router> | lookup <router> <ip> | rip <router> | fail <a> <b> | link <a> <b> <cost> | quit\n";

struct Lab {
    Network net;
    std::map<RouterId, Prefix> prefixes;
    std::map<RouterId, Neighbours> topology;  // the same links, for RIP

    void link(int a, int b, int cost) {
        net.set_link(a, b, cost);
        topology[a][b] = topology[b][a] = cost;
    }
    void fail(int a, int b) {
        if (!topology[a].count(b)) throw std::invalid_argument("no such link");
        net.remove_link(a, b);
        topology[a].erase(b);
        topology[b].erase(a);
    }
    void print(const RouteTable& table) {
        std::cout << std::left << std::setw(20) << "prefix" << std::setw(8) << "router" << std::setw(10) << "next hop"
                  << "cost\n";
        for (auto& [dest, r] : table)
            std::cout << std::setw(20) << to_string(prefixes.at(dest)) << std::setw(8) << dest << std::setw(10)
                      << r.next_hop << r.cost << '\n';
    }
};

void run(Lab& lab, const std::string& line) {
    std::istringstream in(line);
    std::string cmd;
    int a = 0, b = 0, cost = 0;
    if (!(in >> cmd) || cmd[0] == '#') return;
    if (cmd == "router") {
        std::string prefix;
        if (!(in >> a >> prefix)) throw std::invalid_argument("usage: router <id> <prefix>");
        Prefix p = parse_prefix(prefix);
        lab.net.add_router(a);
        lab.prefixes[a] = p;
        lab.topology[a];
    } else if (cmd == "link" && in >> a >> b >> cost) {
        lab.link(a, b, cost);
    } else if (cmd == "fail" && in >> a >> b) {
        lab.fail(a, b);
    } else if (cmd == "route" && in >> a) {
        lab.net.wait_converged();
        lab.print(lab.net.routes(a));
    } else if (cmd == "rip" && in >> a) {
        auto result = run_rip(lab.topology);
        lab.print(result.tables.at(a));
        std::cout << "converged in " << result.rounds << " rounds\n";
    } else if (std::string ip; cmd == "lookup" && in >> a >> ip) {
        lab.net.wait_converged();
        PrefixTrie fib;  // forwarding table
        fib.insert(lab.prefixes.at(a), a);
        for (auto& [dest, r] : lab.net.routes(a)) fib.insert(lab.prefixes.at(dest), r.next_hop);
        auto hop = fib.lookup(parse_ip(ip));
        std::cout << (hop ? (*hop == a ? "directly connected" : "next hop " + std::to_string(*hop)) : "no route") << '\n';
    } else {
        std::cout << kHelp;
    }
}
}  // namespace

int main(int argc, char** argv) {
    std::ifstream file(argc > 1 ? argv[1] : "");
    if (!file) {
        std::cerr << "usage: mini-router <topology file>\n";
        return 1;
    }
    Lab lab;
    std::string line;
    try {
        while (std::getline(file, line)) run(lab, line);
    } catch (const std::exception& e) {
        std::cerr << "topology error in \"" << line << "\": " << e.what() << '\n';
        return 1;
    }
    std::cout << kHelp;
    while (std::cout << "> " << std::flush && std::getline(std::cin, line) && line != "quit") {
        try {
            run(lab, line);
        } catch (const std::exception& e) {
            std::cout << "error: " << e.what() << '\n';
        }
    }
}
