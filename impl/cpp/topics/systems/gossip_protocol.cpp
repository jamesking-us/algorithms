// Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
// spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
// heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
// reaches everyone in a number of rounds that grows like the logarithm of the size.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Spread a rumour from source and return the round in which each node heard it (-1 if never).
// mode is "push", "pull" or "push-pull". Each spreader pushes to `fanout` random neighbours a round;
// with stop > 0, a spreader that finds it told someone who already knew loses interest with
// probability 1 / stop.
std::vector<int> gossip(TracedGraph& g, Tracer& t, std::uint64_t seed, int source, const std::string& mode, int fanout,
                        int stop, int max_rounds) {
  const int n = g.size();
  std::vector<std::vector<int>> neighbours(static_cast<std::size_t>(n));
  for (const Edge& e : g.edges()) {
    neighbours[e.u].push_back(e.v);
    neighbours[e.v].push_back(e.u);
  }
  Prng prng(seed);
  const bool push = mode != "pull";
  const bool pull = mode != "push";
  std::vector<int> heard(static_cast<std::size_t>(n), -1);  // the round each node heard the rumour
  std::vector<bool> spreading(static_cast<std::size_t>(n), false);
  TracedPlot chart = t.plot("informed", {"informed"}, "round", "nodes");

  heard[source] = 0;
  spreading[source] = true;
  g.mark_node(source, "done");
  g.set_value(source, 0);
  int informed = 1;
  chart.add("informed", 0, informed);
  int rounds = 0;
  while (informed < n && rounds < max_rounds) {
    bool anyone = false;
    for (int u = 0; u < n; u++) anyone = anyone || spreading[u];
    if (!pull && !anyone) break;  // nobody is telling the rumour any more
    rounds++;
    t.set("round", rounds);
    std::vector<int> told;  // nodes that heard it this round; they spread it from the next round on
    if (push) {
      for (int u = 0; u < n; u++) {
        if (!spreading[u] || neighbours[u].empty()) continue;
        for (int k = 0; k < fanout; k++) {
          const int v = neighbours[u][prng.next_int(static_cast<int>(neighbours[u].size()))];
          g.inspect(u, v);
          if (heard[v] == -1) {
            heard[v] = rounds;
            told.push_back(v);
            g.mark_edge(u, v, "tree");
            g.mark_node(v, "frontier");
            g.set_value(v, rounds);
          } else if (stop > 0 && prng.next_int(stop) == 0) {
            spreading[u] = false;  // it already knew: lose interest
            g.mark_node(u, "visited");
            break;
          }
        }
      }
    }
    if (pull) {
      for (int v = 0; v < n; v++) {
        if (heard[v] != -1 || neighbours[v].empty()) continue;
        const int u = neighbours[v][prng.next_int(static_cast<int>(neighbours[v].size()))];
        g.inspect(v, u);
        if (heard[u] != -1 && heard[u] < rounds) {  // u knew before this round began
          heard[v] = rounds;
          told.push_back(v);
          g.mark_edge(u, v, "tree");
          g.mark_node(v, "frontier");
          g.set_value(v, rounds);
        }
      }
    }
    for (int v : told) {
      spreading[v] = true;
      g.mark_node(v, "done");
    }
    informed += static_cast<int>(told.size());
    chart.add("informed", rounds, informed);
  }

  if (informed == n) {
    t.note("Every node has heard the rumour after " + std::to_string(rounds) + " rounds");
  } else {
    t.note(std::to_string(n - informed) + " of " + std::to_string(n) + " nodes have not heard the rumour");
  }
  return heard;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Informed");
  t.legend("frontier", "Just heard");
  t.legend("visited", "Lost interest");
  t.legend("tree", "Told");
  TracedGraph g = t.graph("network", input["graph"]);
  gossip(g, t, static_cast<std::uint64_t>(input["seed"].as_int()), static_cast<int>(input["source"].as_int()),
         input["mode"].as_string(), static_cast<int>(input["fanout"].as_int()), static_cast<int>(input["stop"].as_int()),
         static_cast<int>(input["max_rounds"].as_int()));
}

ALGOVIZ_TOPIC("systems/gossip-protocol", run)

}  // namespace
