//! k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.

use algoviz::prelude::*;

/// Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root.
fn distance(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    (plane.x(a) - plane.x(b)).abs() + (plane.y(a) - plane.y(b)).abs()
}

/// The index of the medoid closest to the point; the earliest one if several are equally close.
fn nearest(plane: &TracedPlane, point: usize, medoids: &[usize]) -> usize {
    let mut best = 0;
    for c in 1..medoids.len() {
        if distance(plane, point, medoids[c]) < distance(plane, point, medoids[best]) {
            best = c;
        }
    }
    best
}

/// What PAM reduces: the sum of the distances from every point to its nearest medoid.
fn total_cost(plane: &TracedPlane, points: &[usize], medoids: &[usize]) -> f64 {
    let mut total = 0.0;
    for &p in points {
        total += distance(plane, p, medoids[nearest(plane, p, medoids)]);
    }
    total
}

/// Make the best improving swap until none improves. Return the medoids.
fn k_medoids(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    points: &[usize],
    mut medoids: Vec<usize>,
    markers: &[usize],
    max_swaps: i64,
) -> Vec<usize> {
    let mut groups: Vec<Option<usize>> = vec![None; points.len()];
    for swap in 0..=max_swaps {
        // Everyone joins the nearest medoid; show the total distance this costs.
        for i in 0..points.len() {
            let group = nearest(plane, points[i], &medoids);
            if groups[i] != Some(group) {
                groups[i] = Some(group);
                plane.group(points[i], group);
            }
        }
        let cost = total_cost(plane, points, &medoids);
        t.set("cost", cost);
        chart.add("cost", swap, cost);
        if swap == max_swaps {
            break;
        }

        // Try every swap of a medoid for a point that is not one, and remember the cheapest.
        let mut best_cost = cost;
        let mut best: Option<(usize, usize)> = None; // the medoid's index and the point to put in its place
        for c in 0..medoids.len() {
            for &p in points {
                if medoids.contains(&p) {
                    continue;
                }
                plane.pair(medoids[c], p);
                let mut trial = medoids.clone();
                trial[c] = p;
                let trial_cost = total_cost(plane, points, &trial);
                t.set("candidate cost", trial_cost);
                if trial_cost < best_cost {
                    best_cost = trial_cost;
                    best = Some((c, p));
                }
            }
        }
        t.set("candidate cost", Json::Null);
        let Some((best_c, best_point)) = best else {
            t.note("No swap lowers the total distance: finished");
            break;
        };
        medoids[best_c] = best_point;
        let (x, y) = (plane.x(best_point), plane.y(best_point));
        plane.move_to(markers[best_c], x, y);
    }
    medoids
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    for at in input["points"].as_array() {
        points.push(plane.add(at[0].as_f64(), at[1].as_f64()));
    }
    let chart = t.plot("cost", &["cost"], "swap", "total distance");

    // Start from k different points chosen at random.
    let mut order: Vec<usize> = (0..points.len()).collect();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    prng.shuffle(&mut order);
    let mut medoids = Vec::new();
    let mut markers = Vec::new();
    let k = input["k"].as_usize();
    for c in 0..k {
        let medoid = points[order[c]];
        medoids.push(medoid);
        let (x, y) = (plane.x(medoid), plane.y(medoid));
        let marker = plane.add_with(x, y, format!("medoid {}", c + 1).as_str(), "diamond");
        plane.group(marker, c);
        markers.push(marker);
    }
    k_medoids(&mut plane, &chart, t, &points, medoids, &markers, input["max_swaps"].as_i64());
}
