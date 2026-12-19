//! Bidirectional search: breadth-first search from both ends at once, until the two meet.

use algoviz::prelude::*;

/// One of the two searches: its queue, what it has reached, and how it got there.
struct Side {
    queue: TracedQueue<usize>,
    parent: Vec<Option<usize>>,
    dist: Vec<i64>,         // -1: not reached by this search
    finished: &'static str, // the state its processed nodes are shown in
    processed: usize,       // how many nodes it has taken out of its queue
}

impl Side {
    fn new(g: &TracedGraph, t: &Tracer, name: &str, start: usize, finished: &'static str) -> Side {
        let mut side = Side {
            queue: t.queue_of(name, "g"),
            parent: vec![None; g.size()],
            dist: vec![-1; g.size()],
            finished,
            processed: 0,
        };
        side.dist[start] = 0;
        g.set_value(start, 0);
        g.mark_node(start, "frontier");
        side.queue.push(start);
        side
    }
}

/// Process every node now in the queue: one whole layer.
/// Returns the edge (u, v) on which this search first touches a node of the other one.
fn expand_layer(g: &TracedGraph, side: &mut Side, other: &Side) -> Option<(usize, usize)> {
    for _ in 0..side.queue.size() {
        let u = side.queue.pop();
        side.processed += 1;
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            if other.dist[v] != -1 {
                return Some((u, v)); // v belongs to the other search: the two have met
            }
            if side.dist[v] == -1 {
                side.dist[v] = side.dist[u] + 1;
                side.parent[v] = Some(u);
                g.set_value(v, side.dist[v]);
                g.mark_edge(u, v, "tree");
                g.mark_node(v, "frontier");
                side.queue.push(v);
            }
        }
        g.mark_node(u, side.finished);
    }
    None
}

/// The nodes from `node` back to where this search started.
fn walk_back(side: &Side, node: usize) -> Vec<usize> {
    let mut nodes = vec![node];
    while let Some(p) = side.parent[*nodes.last().unwrap()] {
        nodes.push(p);
    }
    nodes
}

/// Return the nodes of a shortest path from source to target, or an empty list if there is none.
fn bidirectional_search(g: &TracedGraph, t: &Tracer, source: usize, target: usize) -> Vec<usize> {
    if source == target {
        g.mark_node(source, "path");
        return vec![source];
    }
    let mut forward = Side::new(g, t, "forward", source, "visited");
    let mut backward = Side::new(g, t, "backward", target, "done");

    let mut meeting = None;
    let mut forward_turn = true;
    loop {
        let (turn, waiting) = if forward_turn { (&mut forward, &backward) } else { (&mut backward, &forward) };
        if meeting.is_some() || turn.queue.is_empty() || waiting.queue.is_empty() {
            break;
        }
        meeting = expand_layer(g, turn, waiting);
        t.set("nodes processed", forward.processed + backward.processed);
        forward_turn = !forward_turn;
    }
    let Some((first, second)) = meeting else {
        t.note("One search has nothing left to explore, so no path joins the two ends");
        return Vec::new();
    };

    // The meeting edge has one end in each search: a was reached from the source, b from the target.
    let forward_found = forward.dist[first] != -1;
    let a = if forward_found { first } else { second };
    let b = if forward_found { second } else { first };
    let mut path = walk_back(&forward, a);
    path.reverse();
    for node in walk_back(&backward, b) {
        path.push(node);
    }
    t.note(format!(
        "The searches meet on edge {} – {}: {} + 1 + {} = {} edges",
        g.label(a),
        g.label(b),
        forward.dist[a],
        backward.dist[b],
        path.len() - 1
    ));
    for k in 0..path.len() {
        g.mark_node(path[k], "path");
        if k + 1 < path.len() {
            g.mark_edge(path[k], path[k + 1], "path");
        }
    }
    path
}

/// How many nodes ordinary breadth-first search from the source takes out of its queue
/// before it reaches the target, or before it gives up. Runs untraced, for comparison.
fn nodes_processed_by_plain_search(g: &TracedGraph, source: usize, target: usize) -> usize {
    let mut adjacent: Vec<Vec<usize>> = vec![Vec::new(); g.size()];
    for edge in g.edges() {
        adjacent[edge.u].push(edge.v);
        adjacent[edge.v].push(edge.u);
    }
    let mut seen = vec![false; g.size()];
    seen[source] = true;
    let mut queue = vec![source];
    let mut processed = 0;
    while processed < queue.len() && !seen[target] {
        let u = queue[processed];
        processed += 1;
        for &v in &adjacent[u] {
            if !seen[v] {
                seen[v] = true;
                queue.push(v);
            }
        }
    }
    processed
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    let source = input["source"].as_usize();
    let target = input["target"].as_usize();
    bidirectional_search(&g, t, source, target);
    let plain = nodes_processed_by_plain_search(&g, source, target);
    t.note(format!(
        "Breadth-first search from {} alone would have processed {} nodes to learn the same",
        g.label(source),
        plain
    ));
}
