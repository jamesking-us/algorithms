//! Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.

use algoviz::prelude::*;

const UNREACHED: i64 = i64::MAX;

/// The position of node in a bucket.
fn find(buckets: &TracedBuckets, bucket: i64, node: usize) -> usize {
    let mut i = 0;
    while buckets.peek_key(bucket, i) != node as i64 {
        i += 1;
    }
    i
}

/// Return the cost of the cheapest route from source to each node (i64::MAX if none).
///
/// Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
/// its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
/// bucket only ever holds nodes at one distance.
fn dial(g: &TracedGraph, t: &Tracer, source: usize) -> Vec<i64> {
    let mut largest = 0;
    for e in g.edges() {
        largest = largest.max(e.weight as i64);
    }
    let mut buckets = t.buckets("buckets", largest + 1);
    t.note(format!(
        "The largest weight is {}, so {} buckets: a node at distance d waits in bucket d mod {}",
        largest,
        largest + 1,
        largest + 1
    ));
    let mut dist = vec![UNREACHED; g.size()];
    let mut parent = vec![0; g.size()];

    dist[source] = 0;
    g.set_value(source, 0);
    g.mark_node(source, "frontier");
    buckets.put_value_labelled(0, source, 0, g.label(source));
    let mut waiting = 1;
    let mut d = 0; // the distance whose bucket is being emptied
    while waiting > 0 {
        let b = d % (largest + 1);
        t.set("distance", d);
        buckets.probe(b);
        while buckets.size(b) > 0 {
            let u = buckets.peek_key(b, 0) as usize;
            buckets.remove(b, 0);
            waiting -= 1;
            g.mark_node(u, "active");
            for v in g.neighbors(u) {
                let candidate = d + g.weight(u, v) as i64;
                if candidate < dist[v] {
                    if dist[v] != UNREACHED {
                        // v is waiting already: it moves to an earlier bucket
                        g.mark_edge(parent[v], v, "idle");
                        let old = dist[v] % (largest + 1);
                        let at = find(&buckets, old, v);
                        buckets.remove(old, at);
                        waiting -= 1;
                    }
                    dist[v] = candidate;
                    parent[v] = u;
                    g.set_value(v, candidate);
                    g.mark_edge(u, v, "tree");
                    g.mark_node(v, "frontier");
                    buckets.put_value_labelled(candidate % (largest + 1), v, candidate, g.label(v));
                    waiting += 1;
                }
            }
            g.mark_node(u, "done");
        }
        d += 1;
    }
    dist
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    dial(&g, t, input["source"].as_usize());
}
