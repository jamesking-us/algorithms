//! Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//!
//! Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
//! one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
//! (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
//! smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
//! linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
//! iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
//! direction that grows fastest once the constant direction is taken out at every step.

use algoviz::prelude::*;

type Point = (f64, f64);
type Link = (usize, usize);

/// Edges (i, j), i < j, wherever j is among the k nearest points of i or i among those of j.
/// Ties in distance go to the point that comes first.
fn nearest_neighbour_edges(points: &[Point], k: usize) -> Vec<Link> {
    let n = points.len();
    let mut linked = vec![vec![false; n]; n];
    for i in 0..n {
        let mut order: Vec<(f64, usize)> = Vec::new();
        for j in 0..n {
            if j != i {
                let dx = points[i].0 - points[j].0;
                let dy = points[i].1 - points[j].1;
                order.push((dx * dx + dy * dy, j));
            }
        }
        order.sort_by(|a, b| a.partial_cmp(b).unwrap());
        let take = order.len().min(k);
        for &(_, j) in &order[..take] {
            linked[i][j] = true;
            linked[j][i] = true;
        }
    }
    let mut edges = Vec::new();
    for i in 0..n {
        for j in i + 1..n {
            if linked[i][j] {
                edges.push((i, j));
            }
        }
    }
    edges
}

/// Take out the constant direction (subtract the mean) and scale to length 1.
fn deflate_and_normalise(v: &mut [f64]) {
    let mut mean = 0.0;
    for &x in v.iter() {
        mean += x;
    }
    mean /= v.len() as f64;
    let mut length = 0.0;
    for x in v.iter_mut() {
        *x -= mean;
        length += *x * *x;
    }
    length = f64::sqrt(length);
    if length > 0.0 {
        for x in v.iter_mut() {
            *x /= length;
        }
    }
}

/// v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes.
fn rayleigh(v: &[f64], edges: &[Link]) -> f64 {
    let mut total = 0.0;
    for &(i, j) in edges {
        let d = v[i] - v[j];
        total += d * d;
    }
    total
}

fn show(graph: &TracedGraph, chart: &TracedPlot, t: &Tracer, v: &[f64], edges: &[Link], iteration: i64) {
    t.set("iteration", iteration);
    for (i, &x) in v.iter().enumerate() {
        graph.set_value(i, x);
    }
    let estimate = rayleigh(v, edges);
    t.set("v . L v", estimate);
    chart.add("v . L v", iteration, estimate);
}

/// Power iteration with c I - L, keeping the vector at right angles to the constant vector.
///
/// The first `shown` multiplications are shown, then one in `every`, and the last.
#[allow(clippy::too_many_arguments)]
fn fiedler_vector(
    graph: &TracedGraph,
    chart: &TracedPlot,
    t: &Tracer,
    seed: u64,
    max_iterations: i64,
    shown: i64,
    every: i64,
    tolerance: f64,
) -> Vec<f64> {
    let n = graph.size();
    let edges: Vec<Link> = graph.edges().iter().map(|e| (e.u, e.v)).collect();
    let mut neighbours: Vec<Vec<usize>> = vec![Vec::new(); n];
    for &(u, v) in &edges {
        neighbours[u].push(v);
        neighbours[v].push(u);
    }
    let mut shift: f64 = 0.0; // c = twice the largest degree: no eigenvalue of L is larger
    for list in &neighbours {
        shift = shift.max(2.0 * list.len() as f64);
    }
    t.set("c", shift);
    let mut prng = Prng::new(seed);
    let mut v = vec![0.0; n];
    for x in v.iter_mut() {
        *x = 2.0 * prng.next_double() - 1.0;
    }
    deflate_and_normalise(&mut v);
    show(graph, chart, t, &v, &edges, 0);
    let mut iteration = 0;
    while iteration < max_iterations {
        iteration += 1;
        let mut w = vec![0.0; n];
        for i in 0..n {
            let mut total = (shift - neighbours[i].len() as f64) * v[i]; // (c I - L) v, one row at a time
            for &j in &neighbours[i] {
                total += v[j];
            }
            w[i] = total;
        }
        deflate_and_normalise(&mut w);
        let mut change = 0.0;
        for i in 0..n {
            change += (w[i] - v[i]) * (w[i] - v[i]);
        }
        v = w;
        let settled = change < tolerance * tolerance;
        if iteration <= shown || iteration % every == 0 || settled || iteration == max_iterations {
            show(graph, chart, t, &v, &edges, iteration);
        }
        if settled {
            break;
        }
        if iteration == shown && shown < max_iterations {
            t.note(format!("Skipping ahead: showing one multiplication in {every}"));
        }
    }
    v
}

/// Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut.
fn split(graph: &TracedGraph, t: &Tracer, v: &[f64]) -> Vec<usize> {
    let side: Vec<usize> = v.iter().map(|&x| if x >= 0.0 { 0 } else { 1 }).collect();
    for (i, &s) in side.iter().enumerate() {
        graph.mark_node(i, if s == 0 { "visited" } else { "done" });
    }
    let mut cut = 0;
    for e in graph.edges() {
        if side[e.u] != side[e.v] {
            graph.mark_edge(e.u, e.v, "rejected");
            cut += 1;
        }
    }
    t.set("edges cut", cut);
    side
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Cluster 1");
    t.legend("done", "Cluster 2");
    t.legend("rejected", "Cut");
    let bounds = &input["plane"];
    let points: Vec<Point> =
        input["points"].as_array().iter().map(|item| (item[0].as_f64(), item[1].as_f64())).collect();
    let edges = nearest_neighbour_edges(&points, input["k"].as_usize());
    let width = bounds["x_max"].as_f64() - bounds["x_min"].as_f64();
    let height = bounds["y_max"].as_f64() - bounds["y_min"].as_f64();
    let mut nodes = Vec::new();
    for (i, point) in points.iter().enumerate() {
        nodes.push(Json::object(vec![
            ("label", Json::from(((b'A' + i as u8) as char).to_string())),
            ("x", Json::from((point.0 - bounds["x_min"].as_f64()) / width)),
            ("y", Json::from((bounds["y_max"].as_f64() - point.1) / height)),
        ]));
    }
    let links: Vec<Json> = edges.iter().map(|&(u, v)| Json::from(vec![u, v])).collect();
    let graph = t.graph(
        "neighbours",
        &Json::object(vec![
            ("directed", Json::from(false)),
            ("nodes", Json::Array(nodes)),
            ("edges", Json::Array(links)),
        ]),
    );
    let chart = t.plot("cut size", &["v . L v"], "iteration", "v . L v");
    let v = fiedler_vector(
        &graph,
        &chart,
        t,
        input["seed"].as_u64(),
        input["max_iterations"].as_i64(),
        input["shown"].as_i64(),
        input["every"].as_i64(),
        input["tolerance"].as_f64(),
    );
    split(&graph, t, &v);
}
