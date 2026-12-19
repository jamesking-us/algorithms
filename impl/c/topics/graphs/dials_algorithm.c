// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
#include <limits.h>

#include "algoviz/topic.h"

#define UNREACHED INT_MAX

// The position of node in a bucket.
static int find(const AvBuckets *buckets, int bucket, int node) {
  int i = 0;
  while (av_buckets_peek_key(buckets, bucket, i) != node) {
    ++i;
  }
  return i;
}

// Return the cost of the cheapest route from source to each node (INT_MAX if none).
//
// Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
// its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
// bucket only ever holds nodes at one distance.
static int *dial(AvGraph *g, AvTracer *t, int source) {
  int largest = 0;
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    int w = (int)av_graph_edge(g, k).weight;
    if (w > largest) largest = w;
  }
  AvBuckets *buckets = av_buckets(t, "buckets", largest + 1);
  av_notef(t, "The largest weight is %d, so %d buckets: a node at distance d waits in bucket d mod %d", largest,
           largest + 1, largest + 1);
  int *dist = AV_NEW(int, av_graph_size(g));
  int *parent = AV_NEW(int, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) {
    dist[u] = UNREACHED;
    parent[u] = -1;
  }

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_graph_mark_node(g, source, "frontier");
  av_buckets_put_value_label(buckets, 0, source, 0, av_graph_label(g, source));
  int waiting = 1;
  int d = 0;  // the distance whose bucket is being emptied
  while (waiting > 0) {
    int b = d % (largest + 1);
    av_set(t, "distance", av_int(d));
    av_buckets_probe(buckets, b);
    while (av_buckets_size(buckets, b) > 0) {
      int u = av_buckets_peek_key(buckets, b, 0);
      av_buckets_remove(buckets, b, 0);
      waiting -= 1;
      av_graph_mark_node(g, u, "active");
      for (int k = 0; k < av_graph_degree(g, u); k++) {
        int v = av_graph_neighbor(g, u, k);
        int candidate = d + (int)av_graph_weight(g, u, v);
        if (candidate < dist[v]) {
          if (dist[v] != UNREACHED) {  // v is waiting already: it moves to an earlier bucket
            av_graph_mark_edge(g, parent[v], v, "idle");
            int old = dist[v] % (largest + 1);
            av_buckets_remove(buckets, old, find(buckets, old, v));
            waiting -= 1;
          }
          dist[v] = candidate;
          parent[v] = u;
          av_graph_set_value(g, v, candidate);
          av_graph_mark_edge(g, u, v, "tree");
          av_graph_mark_node(g, v, "frontier");
          av_buckets_put_value_label(buckets, candidate % (largest + 1), v, candidate, av_graph_label(g, v));
          waiting += 1;
        }
      }
      av_graph_mark_node(g, u, "done");
    }
    d += 1;
  }
  return dist;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  dial(g, t, (int)av_get_int(input, "source"));
}

ALGOVIZ_TOPIC("graphs/dials-algorithm", run);
