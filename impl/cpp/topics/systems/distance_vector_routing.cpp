// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Table = std::vector<std::vector<int>>;

// A link change: at the start of round `round`, link u-v gets the new cost.
struct Change {
  int round;
  int u;
  int v;
  int cost;
};

// The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations it
// reaches through v are unreachable, so v never routes back through u.
std::vector<int> advertisement(const Table& dist, const Table& via, int u, int v, int infinity, bool poisoned_reverse) {
  std::vector<int> vector = dist[u];
  if (poisoned_reverse) {
    for (int d = 0; d < static_cast<int>(vector.size()); d++) {
      if (d != u && via[u][d] == v) vector[d] = infinity;
    }
  }
  return vector;
}

// Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop), or
// not at all.
void mark_route(TracedGraph& g, const Table& via, int watch, int u, int v) {
  const bool there = via[u][watch] == v;
  const bool back = via[v][watch] == u;
  g.mark_edge(u, v, there && back ? "path" : there || back ? "tree" : "idle");
}

// Run rounds until no router's vector changes and no link change is left, or max_rounds. A cost of
// `infinity` takes a link down. Return every router's final distances.
Table distance_vector(TracedGraph& g, Tracer& t, int infinity, int watch, const std::vector<Change>& changes,
                      bool poisoned_reverse, int max_rounds) {
  const int n = g.size();
  std::vector<std::string> labels;
  for (int u = 0; u < n; u++) labels.push_back(g.label(u));
  TracedGrid table = t.table("distances", labels, labels);  // row u: router u's distance to each destination
  std::vector<std::vector<int>> neighbours(static_cast<std::size_t>(n));
  for (const Edge& e : g.edges()) {
    neighbours[e.u].push_back(e.v);
    neighbours[e.v].push_back(e.u);
  }
  Table dist(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), infinity));
  Table via(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(n), -1));  // next hop of each route
  // heard[u][v]: v's last vector to u, empty if v has said nothing yet.
  std::vector<Table> heard(static_cast<std::size_t>(n), Table(static_cast<std::size_t>(n)));
  for (int u = 0; u < n; u++) {
    dist[u][u] = 0;
    via[u][u] = u;
    table.set(u, u, 0);
  }
  g.mark_node(watch, "target");
  g.set_value(watch, 0);

  std::vector<int> advertise;  // at first every router sends its vector
  for (int u = 0; u < n; u++) advertise.push_back(u);
  std::vector<std::pair<int, int>> marked;  // cells that changed in the last round
  int rounds = 0;
  std::size_t next_change = 0;
  while (rounds < max_rounds) {
    if (advertise.empty()) {
      if (next_change == changes.size()) {
        t.note("No vector changed in round " + std::to_string(rounds) + ": the tables have converged");
        return dist;
      }
      t.note("No vector changed in round " + std::to_string(rounds) +
             ": the tables have converged, until a link changes");
      rounds = std::max(rounds, changes[next_change].round - 1);
    }
    rounds++;
    t.set("round", rounds);
    std::vector<bool> hears(static_cast<std::size_t>(n), false);  // routers that must recompute

    while (next_change < changes.size() && changes[next_change].round <= rounds) {
      const Change& change = changes[next_change];
      next_change++;
      const int u = change.u;
      const int v = change.v;
      g.set_weight(u, v, change.cost);
      if (change.cost >= infinity) {
        g.label_edge(u, v, "down");
        t.note("The link " + labels[u] + "-" + labels[v] + " goes down");
      } else {
        g.clear_edge_label(u, v);
        t.note("The link " + labels[u] + "-" + labels[v] + " now costs " + std::to_string(change.cost));
      }
      hears[u] = true;
      hears[v] = true;
      for (int w : {u, v}) {
        if (std::find(advertise.begin(), advertise.end(), w) == advertise.end()) {
          advertise.push_back(w);  // tell the new neighbour, if it is one, what it can reach
        }
      }
      std::sort(advertise.begin(), advertise.end());
    }

    for (int u : advertise) {
      for (int v : neighbours[u]) {
        if (g.weight(u, v) < infinity) {
          g.inspect(u, v);
          heard[v][u] = advertisement(dist, via, u, v, infinity, poisoned_reverse);
          hears[v] = true;
        }
      }
    }

    for (const auto& [r, c] : marked) {
      table.mark(r, c, dist[r][c] >= infinity ? "rejected" : "idle");
    }
    marked.clear();
    advertise.clear();
    for (int u = 0; u < n; u++) {
      if (!hears[u]) continue;
      bool changed = false;
      for (int d = 0; d < n; d++) {
        if (d == u) continue;
        int best = infinity;
        int hop = -1;
        for (int v : neighbours[u]) {
          const int cost = static_cast<int>(g.weight(u, v));
          if (cost >= infinity || heard[u][v].empty()) continue;  // the link is down, or v has said nothing yet
          const int candidate = std::min(cost + heard[u][v][d], infinity);
          if (candidate < best) {
            best = candidate;
            hop = v;
          }
        }
        if (best == dist[u][d] && hop == via[u][d]) continue;
        const int old = via[u][d];
        dist[u][d] = best;
        via[u][d] = hop;
        changed = true;
        table.set(u, d, best);
        table.mark(u, d, "frontier");
        marked.emplace_back(u, d);
        if (d == watch) {
          g.set_value(u, best);
          if (old != hop && old >= 0) mark_route(g, via, watch, u, old);
          if (old != hop && hop >= 0) mark_route(g, via, watch, u, hop);
        }
      }
      if (changed) advertise.push_back(u);
    }
  }
  t.note("Stopped after " + std::to_string(max_rounds) + " rounds");
  return dist;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Changed");
  t.legend("rejected", "Unreachable");
  t.legend("tree", "Route");
  t.legend("path", "Routing loop");
  t.legend("target", "Destination");
  TracedGraph g = t.graph("network", input["graph"]);
  std::vector<Change> changes;
  for (const Json& change : input["changes"].as_array()) {
    changes.push_back({static_cast<int>(change[0].as_int()), static_cast<int>(change[1].as_int()),
                       static_cast<int>(change[2].as_int()), static_cast<int>(change[3].as_int())});
  }
  distance_vector(g, t, static_cast<int>(input["infinity"].as_int()), static_cast<int>(input["watch"].as_int()), changes,
                  input["poisoned_reverse"].as_bool(), static_cast<int>(input["max_rounds"].as_int()));
}

ALGOVIZ_TOPIC("systems/distance-vector-routing", run)

}  // namespace
