//! k-means: split points into k groups by moving each group's centroid to the mean of its points.

use algoviz::prelude::*;

/// The squared straight-line distance between two points of the plane.
fn squared_distance(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(a) - plane.x(b);
    let dy = plane.y(a) - plane.y(b);
    dx * dx + dy * dy
}

/// Initialisation: start each centroid on a different data point, chosen at random.
fn choose_centroids(plane: &mut TracedPlane, points: &[usize], k: usize, prng: &mut Prng) -> Vec<usize> {
    let mut order: Vec<usize> = (0..points.len()).collect();
    prng.shuffle(&mut order);
    let mut centroids = Vec::new();
    for c in 0..k {
        let start = points[order[c]];
        let label = format!("centre {}", c + 1);
        let centroid = plane.add_with(plane.x(start), plane.y(start), label.as_str(), "diamond");
        plane.group(centroid, c);
        centroids.push(centroid);
    }
    centroids
}

/// The index of the centroid closest to the point; the earliest one if several are equally close.
fn nearest(plane: &TracedPlane, point: usize, centroids: &[usize]) -> usize {
    let mut best = 0;
    let mut best_distance = 0.0;
    for (c, &centroid) in centroids.iter().enumerate() {
        plane.pair(point, centroid);
        let distance = squared_distance(plane, point, centroid);
        if c == 0 || distance < best_distance {
            best = c;
            best_distance = distance;
        }
    }
    best
}

/// What k-means reduces: the sum of squared distances from every point to its own centroid.
fn total_error(plane: &TracedPlane, points: &[usize], centroids: &[usize], assignment: &[Option<usize>]) -> f64 {
    let mut total = 0.0;
    for (i, &point) in points.iter().enumerate() {
        total += squared_distance(plane, point, centroids[assignment[i].unwrap()]);
    }
    total
}

/// Move the centroids until no point changes group. Return the group of each point.
fn k_means(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    points: &[usize],
    centroids: &[usize],
    max_rounds: i64,
) -> Vec<Option<usize>> {
    let mut assignment: Vec<Option<usize>> = vec![None; points.len()];
    for round in 1..=max_rounds {
        t.set("round", round);
        // Assignment step: every point joins the group of its nearest centroid.
        let mut changed = 0;
        for (i, &point) in points.iter().enumerate() {
            let group = nearest(plane, point, centroids);
            if assignment[i] != Some(group) {
                assignment[i] = Some(group);
                plane.group(point, group);
                changed += 1;
            }
        }
        t.set("changed", changed);
        chart.add("error", round, total_error(plane, points, centroids, &assignment));
        if changed == 0 {
            t.note("No point changed group, so no centroid will move: finished");
            break;
        }

        // Update step: every centroid moves to the mean of its group.
        for (c, &centroid) in centroids.iter().enumerate() {
            let mut sum_x = 0.0;
            let mut sum_y = 0.0;
            let mut count = 0;
            for (i, &point) in points.iter().enumerate() {
                if assignment[i] == Some(c) {
                    sum_x += plane.x(point);
                    sum_y += plane.y(point);
                    count += 1;
                }
            }
            if count == 0 {
                continue; // a centroid that lost all its points stays where it is
            }
            let mean_x = sum_x / count as f64;
            let mean_y = sum_y / count as f64;
            if mean_x != plane.x(centroid) || mean_y != plane.y(centroid) {
                plane.move_to(centroid, mean_x, mean_y);
            }
        }
    }
    assignment
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    for point in input["points"].as_array() {
        points.push(plane.add(point[0].as_f64(), point[1].as_f64()));
    }
    let chart = t.plot("error", &["error"], "round", "squared distance");
    let mut prng = Prng::new(input["seed"].as_u64());
    let centroids = choose_centroids(&mut plane, &points, input["k"].as_usize(), &mut prng);
    k_means(&mut plane, &chart, t, &points, &centroids, input["max_rounds"].as_i64());
}
