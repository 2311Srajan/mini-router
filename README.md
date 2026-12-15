# Mini Router

**Live demo:** https://2311srajan.github.io/mini-router/

A small routing simulator in C++17. It shows how routers learn paths, what happens when a link fails, and how a packet's next hop is chosen. Every router runs in its own thread.

It is a learning project. It models the ideas behind OSPF and RIP. It does not implement the real packet formats, timers, areas or authentication, and it does not talk to real routers.

## What it does

| Part | Idea | Where |
|---|---|---|
| Link-state flooding | Each router describes its own links in an LSA and floods it. A sequence number stops old news. | `src/network.cpp` |
| Shortest paths | Dijkstra with a priority queue over the link-state database. | `src/routing.cpp` |
| Distance vector | RIP-style hop counts with split horizon and poisoned reverse. 16 means unreachable. | `src/routing.cpp` |
| Forwarding lookup | Longest-prefix match in a binary trie, at most 32 steps per lookup. | `src/prefix_trie.cpp` |

## Threads and locks

- Each router has a thread and an inbox (a queue, a mutex and a condition variable). Routers only talk through inboxes.
- No router sends while holding its state lock, so two routers cannot deadlock waiting for each other.
- The network counts messages that are sent but not yet handled. At zero, flooding is over and the routes can be read.

## Browser demo

`docs/` holds the live demo. `web/build.sh` compiles `routing.cpp` and `prefix_trie.cpp` to WebAssembly, so the page runs the same C++ code. It skips the threads and flooding, because browsers limit threads, and starts from the database that flooding ends in. `node web/test.mjs` checks the compiled file.

## Run

```bash
cmake -S . -B build && cmake --build build
./build/mini-router topologies/square.txt
```

```
> lookup 1 10.0.3.77
next hop 2
> fail 2 3
> lookup 1 10.0.3.77
next hop 4
```

## Test

```bash
ctest --test-dir build --output-on-failure
cmake -S . -B tsan -DSANITIZE=thread && cmake --build tsan && ./tsan/tests
```

Nine tests. Among them: 20 random 12-router networks with link changes must match Floyd-Warshall, a different shortest-path algorithm, and 5,000 random prefixes must match a plain linear search. CI runs the browser build's checks and repeats the tests with ThreadSanitizer (data races) and with AddressSanitizer and UndefinedBehaviorSanitizer (memory errors).
