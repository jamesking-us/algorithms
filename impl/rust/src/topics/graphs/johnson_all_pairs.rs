//! Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and
//! running Dijkstra from each node.

use algoviz::prelude::*;

const W: usize = 0; // the two rows of the weights table
const NEW_W: usize = 1;

/// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
fn mark_negative_cycle(g: &TracedGraph, v: usize, parent: &[Option<usize>]) {
    let mut start = v;
    for _ in 0..g.size() {
        start = parent[start].unwrap();
    }
    let mut node = start;
    loop {
        g.mark_node(node, "path");
        g.mark_edge(parent[node].unwrap(), node, "path");
        node = parent[node].unwrap();
        if node == start {
            break;
        }
    }
}

/// Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
/// Returns nothing if the graph has a negative cycle. q reaches every node, so every h is known.
fn potentials(g: &TracedGraph, t: &Tracer, q: usize) -> Option<Vec<i64>> {
    let n = g.size();
    let mut h = vec![0i64; n];
    let mut reached = vec![false; n];
    let mut parent: Vec<Option<usize>> = vec![None; n];
    reached[q] = true;
    g.set_value(q, 0);
    g.mark_node(q, "active");

    for number in 1..=n {
        t.set("pass", number);
        let mut improved = false;
        for edge in g.edges() {
            let weight = edge.weight as i64;
            g.inspect(edge.u, edge.v);
            if reached[edge.u] && (!reached[edge.v] || h[edge.u] + weight < h[edge.v]) {
                parent[edge.v] = Some(edge.u);
                if number == n {
                    // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                    mark_negative_cycle(g, edge.v, &parent);
                    t.note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist");
                    return None;
                }
                reached[edge.v] = true;
                h[edge.v] = h[edge.u] + weight;
                g.set_value(edge.v, h[edge.v]);
                improved = true;
            }
        }
        if !improved {
            break; // a whole pass changed nothing, so no later pass can either
        }
    }
    g.mark_node(q, "rejected"); // q has done its work
    Some(h)
}

/// Return the cost of the cheapest route from source to each node, or -1 where there is none.
/// No weight may be negative.
fn dijkstra(g: &TracedGraph, frontier: &mut TracedPriorityQueue<usize>, source: usize) -> Vec<i64> {
    let mut dist = vec![-1i64; g.size()];
    let mut done = vec![false; g.size()];

    dist[source] = 0;
    g.set_value(source, 0);
    g.mark_node(source, "frontier");
    frontier.push(source, 0);

    while !frontier.is_empty() {
        let u = frontier.pop();
        if done[u] {
            continue; // a stale entry: u was settled earlier by a cheaper route
        }
        done[u] = true;
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            let candidate = dist[u] + g.weight(u, v) as i64;
            if dist[v] == -1 || candidate < dist[v] {
                dist[v] = candidate;
                g.set_value(v, candidate);
                g.mark_node(v, "frontier");
                frontier.push(v, candidate);
            }
        }
        g.mark_node(u, "done");
    }
    dist
}

/// The graph and one more node, which has an edge of weight 0 to every other node.
fn with_new_node(graph: &Json, new_node: &Json) -> Json {
    let mut nodes = graph["nodes"].as_array().to_vec();
    let n = nodes.len();
    nodes.push(new_node.clone());
    let mut edges = Vec::new();
    for v in 0..n {
        edges.push(Json::from(vec![n, v, 0]));
    }
    for edge in graph["edges"].as_array() {
        edges.push(edge.clone());
    }
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
}

type Distances = Vec<Vec<Option<i64>>>;

/// Return the cost of the cheapest route from each node to each node (None where there is none).
/// `graph` is a directed graph in the standard input shape; its weights may be negative.
/// Returns nothing if it has a negative cycle.
fn johnson(graph: &Json, new_node: &Json, t: &Tracer) -> Option<Distances> {
    let n = graph["nodes"].len();
    let mut edges = Vec::new();
    for edge in graph["edges"].as_array() {
        edges.push(Edge { u: edge[0].as_usize(), v: edge[1].as_usize(), weight: edge[2].as_f64() });
    }

    // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
    let g = t.graph("g", &with_new_node(graph, new_node));
    let h = potentials(&g, t, n)?;

    // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
    let mut all_zero = true;
    for v in 0..n {
        all_zero = all_zero && h[v] == 0;
    }
    if all_zero {
        t.note("No edge is negative, so every h is 0 and reweighting changes nothing");
    }
    let mut names = Vec::new();
    for edge in &edges {
        names.push(format!("{}→{}", g.label(edge.u), g.label(edge.v)));
    }
    let mut weights = t.table("weights", &["w", "w'"], &names);
    let mut new_edges = Vec::new();
    for (k, edge) in edges.iter().enumerate() {
        let u = edge.u;
        let v = edge.v;
        let weight = edge.weight as i64;
        weights.set(W, k, weight);
        weights.set(NEW_W, k, weight + h[u] - h[v]);
        new_edges.push(Json::from(vec![u as i64, v as i64, weight + h[u] - h[v]]));
    }
    let reweighted = t.graph(
        "reweighted",
        &Json::object(vec![
            ("directed", Json::from(true)),
            ("nodes", graph["nodes"].clone()),
            ("edges", Json::Array(new_edges)),
        ]),
    );

    // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
    let mut frontier = t.priority_queue_of("frontier", "reweighted");
    let mut labels = Vec::new();
    for v in 0..n {
        labels.push(g.label(v).to_string());
    }
    let mut dist = t.table("dist", &labels, &labels); // row: from, column: to
    let mut result: Distances = vec![vec![None; n]; n];
    let mut shown = vec![false; n];
    for source in 0..n {
        t.set("source", labels[source].as_str());
        if source == 1 {
            t.note("The other sources run Dijkstra in the same way: from here on only its results are shown");
        }
        if source >= 1 {
            t.pause();
        }
        let reached = dijkstra(&reweighted, &mut frontier, source);
        if source >= 1 {
            t.resume();
            for v in 0..n {
                if reached[v] != -1 {
                    reweighted.set_value(v, reached[v]);
                    if !shown[v] {
                        reweighted.mark_node(v, "done");
                    }
                } else if shown[v] {
                    reweighted.clear_value(v);
                    reweighted.mark_node(v, "idle");
                }
            }
        }
        if source == 0 {
            t.note(
                "Every route from u to v changed by the same amount, h(u) − h(v). Take it back out: distance = reweighted distance − h(u) + h(v)",
            );
        }
        for v in 0..n {
            shown[v] = reached[v] != -1;
            if reached[v] != -1 {
                result[source][v] = Some(reached[v] - h[source] + h[v]);
                dist.set(source, v, reached[v] - h[source] + h[v]);
            }
        }
    }
    Some(result)
}

pub fn run(input: &Json, t: &Tracer) {
    johnson(&input["graph"], &input["new_node"], t);
}
