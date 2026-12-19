//! 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.

use algoviz::prelude::*;

/// An exchange must save more than rounding error. Without this margin two tours of equal length
/// could be exchanged for one another for ever.
const MARGIN: f64 = 1e-9;

type Table = Vec<Vec<f64>>;

/// City names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{}{}", letter, i / 26) }
}

/// The square root by Newton's iteration.
///
/// A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
/// Newton's iteration is written out, with a fixed number of steps, so that all four languages of
/// this site compute exactly the same lengths. In your own code, call f64::sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..40 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// The straight-line distance between every two of the cities 0..cities-1, worked out once.
fn distances(plane: &TracedPlane, cities: usize) -> Table {
    let mut table = Vec::new();
    for a in 0..cities {
        let mut row = Vec::new();
        for b in 0..cities {
            let dx = plane.x(b) - plane.x(a);
            let dy = plane.y(b) - plane.y(a);
            row.push(square_root(dx * dx + dy * dy));
        }
        table.push(row);
    }
    table
}

/// The length of the closed tour: every leg, and the leg from the last city back to the first.
fn tour_length(tour: &[usize], distance: &Table) -> f64 {
    let mut total = 0.0;
    for i in 0..tour.len() {
        total += distance[tour[i]][tour[(i + 1) % tour.len()]];
    }
    total
}

/// The two ends of the leg from a to b, for drawing it.
fn edge(plane: &TracedPlane, a: usize, b: usize) -> [(f64, f64); 2] {
    [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))]
}

/// Where the cities of the tour are, in the order they are visited.
fn route(plane: &TracedPlane, tour: &[usize]) -> Vec<(f64, f64)> {
    tour.iter().map(|&city| (plane.x(city), plane.y(city))).collect()
}

/// Add the tour's length after this many exchanges to the chart.
fn record(chart: &TracedPlot, t: &Tracer, exchanges: i64, length: f64) {
    chart.add("length", exchanges, length);
    t.set("tour length", length);
}

/// Shorten the tour in place until no exchange of two edges shortens it further.
fn two_opt(plane: &TracedPlane, chart: &TracedPlot, t: &Tracer, tour: &mut [usize], distance: &Table) {
    let n = tour.len();
    let mut exchanges = 0;
    record(chart, t, exchanges, tour_length(tour, distance));
    let mut sweep = 0;
    let mut improved = true;
    while improved {
        improved = false;
        sweep += 1;
        t.set("sweep", sweep);
        for i in 0..n.saturating_sub(2) {
            plane.path("first edge", &edge(plane, tour[i], tour[i + 1]), false, "active");
            for j in i + 2..n {
                if i == 0 && j == n - 1 {
                    continue; // these two edges meet at the first city: there is nothing to exchange
                }
                let a = tour[i];
                let b = tour[i + 1];
                let c = tour[j];
                let d = tour[(j + 1) % n];
                plane.path("second edge", &edge(plane, c, d), false, "active");
                // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
                let saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d]);
                if saving > MARGIN {
                    // The exchange reverses the part of the tour from b to c.
                    tour[i + 1..j + 1].reverse();
                    improved = true;
                    exchanges += 1;
                    plane.path("tour", &route(plane, tour), true, None);
                    plane.path("first edge", &edge(plane, a, c), false, "active");
                    plane.path("second edge", &edge(plane, b, d), false, "active");
                    record(chart, t, exchanges, tour_length(tour, distance));
                }
            }
        }
    }
    t.note("A whole sweep found no exchange that shortens the tour: it is 2-optimal");
    plane.path("first edge", &[], false, None);
    plane.path("second edge", &[], false, None);
    plane.path("tour", &route(plane, tour), true, "done");
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut tour = Vec::new(); // in the order given
    for city in input["cities"].as_array() {
        let label = name(tour.len());
        tour.push(plane.add_with(city[0].as_f64(), city[1].as_f64(), label.as_str(), "dot"));
    }
    plane.path("tour", &route(&plane, &tour), true, None);
    let chart = t.plot("tour length", &["length"], "exchanges", "length");
    let distance = distances(&plane, tour.len());
    two_opt(&plane, &chart, t, &mut tour, &distance);
}
