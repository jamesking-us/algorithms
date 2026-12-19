//! Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.

use algoviz::prelude::*;

/// The length of the closed tour, including the leg from the last city back to the first.
fn tour_length(g: &TracedGraph, tour: &[usize]) -> i64 {
    let mut total = 0;
    for i in 0..tour.len() {
        total += g.weight(tour[i], tour[(i + 1) % tour.len()]) as i64;
    }
    total
}

/// Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge.
fn nearest_neighbour(g: &TracedGraph, t: &Tracer, start: usize) -> Vec<usize> {
    let mut visited = vec![false; g.size()];
    let mut tour = vec![start];
    visited[start] = true;
    g.mark_node(start, "active");
    g.set_value(start, 1);
    let mut current = start;
    let mut length = 0;
    while tour.len() < g.size() {
        let mut nearest: Option<usize> = None;
        for v in g.neighbors(current) {
            if !visited[v] && nearest.is_none_or(|w| g.weight(current, v) < g.weight(current, w)) {
                nearest = Some(v);
            }
        }
        let nearest = nearest.unwrap();
        g.mark_node(current, "done");
        g.mark_edge(current, nearest, "path");
        visited[nearest] = true;
        tour.push(nearest);
        g.set_value(nearest, tour.len() as f64);
        g.mark_node(nearest, "active");
        length += g.weight(current, nearest) as i64;
        t.set("tour length", length);
        current = nearest;
    }
    g.mark_node(current, "done");
    g.mark_edge(current, start, "path"); // every city is visited: go home
    length += g.weight(current, start) as i64;
    t.set("tour length", length);
    tour
}

/// Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps.
fn two_opt(g: &TracedGraph, t: &Tracer, tour: &mut [usize]) {
    let n = tour.len();
    let mut length = tour_length(g, tour);
    let mut improved = true;
    while improved {
        improved = false;
        for i in 0..n.saturating_sub(2) {
            for j in i + 2..n {
                if i == 0 && j == n - 1 {
                    continue; // these two legs meet at the first city: there is nothing to exchange
                }
                let (a, b) = (tour[i], tour[i + 1]);
                let (c, d) = (tour[j], tour[(j + 1) % n]);
                g.mark_edge(a, b, "active");
                g.mark_edge(c, d, "active");
                // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
                g.inspect(a, c);
                g.inspect(b, d);
                let change = (g.weight(a, c) + g.weight(b, d) - g.weight(a, b) - g.weight(c, d)) as i64;
                if change < 0 {
                    g.mark_edge(a, b, "idle");
                    g.mark_edge(c, d, "idle");
                    g.mark_edge(a, c, "path");
                    g.mark_edge(b, d, "path");
                    tour[i + 1..j + 1].reverse(); // the cities from b to c, in reverse
                    for k in i + 1..=j {
                        g.set_value(tour[k], k + 1);
                    }
                    length += change;
                    t.set("tour length", length);
                    improved = true;
                } else {
                    g.mark_edge(a, b, "path");
                    g.mark_edge(c, d, "path");
                }
            }
        }
    }
}

/// Return a tour through every city, starting and ending at start.
fn plan_tour(g: &TracedGraph, t: &Tracer, start: usize) -> Vec<usize> {
    let mut tour = nearest_neighbour(g, t, start);
    let greedy = tour_length(g, &tour);
    t.set("nearest-neighbour length", greedy);
    t.note(format!("The nearest-neighbour tour is {greedy} long. Now try every exchange of two legs"));
    two_opt(g, t, &mut tour);
    let shorter = greedy - tour_length(g, &tour);
    if shorter > 0 {
        t.note(format!("No exchange helps any more: 2-opt made the tour {shorter} shorter"));
    } else {
        t.note("No exchange helps: the nearest-neighbour tour was already 2-optimal");
    }
    tour
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("map", &input["graph"]);
    plan_tour(&g, t, input["start"].as_usize());
}
