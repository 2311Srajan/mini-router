// A network of routers, one thread each. Routers share nothing: they exchange LSAs through inboxes
// and flood every new LSA to their neighbours until all databases agree.
#pragma once
#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>

#include "routing.hpp"

class Network {
public:
    Network() = default;
    ~Network();
    Network(const Network&) = delete;
    Network& operator=(const Network&) = delete;

    void add_router(RouterId id);
    void set_link(RouterId a, RouterId b, int cost);  // adds a link or changes its cost
    void remove_link(RouterId a, RouterId b);

    void wait_converged();  // returns when no LSA is queued or being processed
    Lsdb database(RouterId id) const;
    RouteTable routes(RouterId id) const { return shortest_paths(database(id), id); }
    uint64_t messages() const { return messages_; }

private:
    struct Message {
        RouterId from;
        Lsa lsa;
    };
    struct Router {
        RouterId id = 0;
        std::mutex inbox_mutex;
        std::condition_variable inbox_ready;
        std::queue<Message> inbox;
        bool stopping = false;

        mutable std::mutex state_mutex;  // guards links, lsdb and seq
        Neighbours links;
        Lsdb lsdb;
        uint64_t seq = 0;

        std::thread worker;
    };

    Router& router(RouterId id) const;
    void send(RouterId from, RouterId to, const Lsa& lsa);
    void run(Router& r);
    void handle(Router& r, const Message& m);
    void change_link(Router& r, RouterId neighbour, int cost);  // cost 0 removes the link

    std::map<RouterId, std::unique_ptr<Router>> routers_;
    std::atomic<uint64_t> messages_{0};
    std::mutex pending_mutex_;
    std::condition_variable all_quiet_;
    int pending_ = 0;  // messages sent but not fully handled
};
