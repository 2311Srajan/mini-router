#include "network.hpp"

#include <stdexcept>
#include <vector>

Network::~Network() {
    for (auto& [id, r] : routers_) {
        {
            std::lock_guard lock(r->inbox_mutex);
            r->stopping = true;
        }
        r->inbox_ready.notify_one();
    }
    for (auto& [id, r] : routers_) r->worker.join();
}

Network::Router& Network::router(RouterId id) const {
    auto it = routers_.find(id);
    if (it == routers_.end()) throw std::out_of_range("no such router: " + std::to_string(id));
    return *it->second;
}

void Network::add_router(RouterId id) {
    if (routers_.count(id)) return;
    // Worker threads read routers_ while flooding, so the map may only change when the network is quiet.
    wait_converged();
    auto r = std::make_unique<Router>();
    r->id = id;
    r->lsdb[id] = Lsa{id, 0, {}};
    Router& ref = *r;
    routers_.emplace(id, std::move(r));
    ref.worker = std::thread([this, &ref] { run(ref); });
}

void Network::set_link(RouterId a, RouterId b, int cost) {
    if (a == b || cost <= 0) throw std::invalid_argument("a link needs two routers and a positive cost");
    Router &ra = router(a), &rb = router(b);
    change_link(ra, b, cost);
    change_link(rb, a, cost);
}

void Network::remove_link(RouterId a, RouterId b) {
    Router &ra = router(a), &rb = router(b);
    change_link(ra, b, 0);
    change_link(rb, a, 0);
}

void Network::change_link(Router& r, RouterId neighbour, int cost) {
    Lsa mine;
    std::vector<Lsa> sync;
    Neighbours links;
    {
        std::lock_guard lock(r.state_mutex);
        bool is_new = cost > 0 && !r.links.count(neighbour);
        if (cost > 0) r.links[neighbour] = cost;
        else r.links.erase(neighbour);
        mine = Lsa{r.id, ++r.seq, r.links};
        r.lsdb[r.id] = mine;
        links = r.links;
        // A new neighbour may have missed everything so far: give it the full database.
        if (is_new)
            for (auto& [id, lsa] : r.lsdb) sync.push_back(lsa);
    }
    // Send after unlocking, so a router never holds two locks and two routers cannot deadlock.
    for (auto& lsa : sync) send(r.id, neighbour, lsa);
    for (auto& [n, c] : links) send(r.id, n, mine);
}

void Network::send(RouterId from, RouterId to, const Lsa& lsa) {
    {
        std::lock_guard lock(pending_mutex_);
        ++pending_;  // counted before it is queued, so wait_converged cannot miss it
    }
    ++messages_;
    Router& r = router(to);
    {
        std::lock_guard lock(r.inbox_mutex);
        r.inbox.push({from, lsa});
    }
    r.inbox_ready.notify_one();
}

void Network::run(Router& r) {
    for (;;) {
        Message m;
        {
            std::unique_lock lock(r.inbox_mutex);
            r.inbox_ready.wait(lock, [&] { return r.stopping || !r.inbox.empty(); });
            if (r.stopping) return;
            m = std::move(r.inbox.front());
            r.inbox.pop();
        }
        handle(r, m);
        // The flooded copies were counted inside handle, so pending_ reaches 0 only when all is quiet.
        std::lock_guard lock(pending_mutex_);
        if (--pending_ == 0) all_quiet_.notify_all();
    }
}

void Network::handle(Router& r, const Message& m) {
    Neighbours links;
    {
        std::lock_guard lock(r.state_mutex);
        auto it = r.lsdb.find(m.lsa.origin);
        if (it != r.lsdb.end() && it->second.seq >= m.lsa.seq) return;  // old news: this ends the flood
        r.lsdb[m.lsa.origin] = m.lsa;
        links = r.links;
    }
    for (auto& [neighbour, cost] : links)
        if (neighbour != m.from) send(r.id, neighbour, m.lsa);
}

void Network::wait_converged() {
    std::unique_lock lock(pending_mutex_);
    all_quiet_.wait(lock, [&] { return pending_ == 0; });
}

Lsdb Network::database(RouterId id) const {
    Router& r = router(id);
    std::lock_guard lock(r.state_mutex);
    return r.lsdb;
}
