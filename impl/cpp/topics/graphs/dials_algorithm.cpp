// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
#include <algorithm>
#include <climits>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int UNREACHED = INT_MAX;

// The position of node in a bucket.
int find(const TracedBuckets& buckets, int bucket, int node) {
  int i = 0;
  while (buckets.peek_key(bucket, i) != node) {
    ++i;
  }
  return i;
}

// Return the cost of the cheapest route from source to each node (INT_MAX if none).
//
// Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
// its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
// bucket only ever holds nodes at one distance.
std::vector<int> dial(TracedGraph& g, Tracer& t, int source) {
  int largest = 0;
  for (const Edge& e : g.edges()) {
    largest = std::max(largest, static_cast<int>(e.weight));
  }
  TracedBuckets buckets = t.buckets("buckets", largest + 1);
  t.note("The largest weight is " + std::to_string(largest) + ", so " + std::to_string(largest + 1) +
         " buckets: a node at distance d waits in bucket d mod " + std::to_string(largest + 1));
  std::vector<int> dist(g.size(), UNREACHED);
  std::vector<int> parent(g.size(), -1);

  dist[source] = 0;
  g.set_value(source, 0);
  g.mark_node(source, "frontier");
  buckets.put(0, source, 0, g.label(source));
  int waiting = 1;
  int d = 0;  // the distance whose bucket is being emptied
  while (waiting > 0) {
    int b = d % (largest + 1);
    t.set("distance", d);
    buckets.probe(b);
    while (buckets.size(b) > 0) {
      int u = buckets.peek_key(b, 0);
      buckets.remove(b, 0);
      waiting -= 1;
      g.mark_node(u, "active");
      for (int v : g.neighbors(u)) {
        int candidate = d + static_cast<int>(g.weight(u, v));
        if (candidate < dist[v]) {
          if (dist[v] != UNREACHED) {  // v is waiting already: it moves to an earlier bucket
            g.mark_edge(parent[v], v, "idle");
            int old = dist[v] % (largest + 1);
            buckets.remove(old, find(buckets, old, v));
            waiting -= 1;
          }
          dist[v] = candidate;
          parent[v] = u;
          g.set_value(v, candidate);
          g.mark_edge(u, v, "tree");
          g.mark_node(v, "frontier");
          buckets.put(candidate % (largest + 1), v, candidate, g.label(v));
          waiting += 1;
        }
      }
      g.mark_node(u, "done");
    }
    d += 1;
  }
  return dist;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  dial(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/dials-algorithm", run)

}  // namespace
