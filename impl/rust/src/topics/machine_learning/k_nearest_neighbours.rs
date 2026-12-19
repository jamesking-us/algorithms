//! k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.

use algoviz::prelude::*;

/// The squared straight-line distance between two points of the plane.
fn squared_distance(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(a) - plane.x(b);
    let dy = plane.y(a) - plane.y(b);
    dx * dx + dy * dy
}

/// The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first.
fn k_nearest(plane: &TracedPlane, query: usize, points: &[usize], k: usize) -> Vec<usize> {
    let mut nearest: Vec<usize> = Vec::new();
    let mut distances: Vec<f64> = Vec::new();
    for (i, &point) in points.iter().enumerate() {
        plane.pair(query, point);
        let distance = squared_distance(plane, query, point);
        // Find where this point belongs among the nearest found so far.
        let mut place = nearest.len();
        while place > 0 && distance < distances[place - 1] {
            place -= 1;
        }
        if place < k {
            nearest.insert(place, i);
            distances.insert(place, distance);
            plane.mark(point, "frontier");
            if nearest.len() > k {
                plane.mark(points[nearest[k]], "idle");
                nearest.pop();
                distances.pop();
            }
        }
    }
    nearest
}

/// Positions around a circle, close enough together to draw it.
fn circle(cx: f64, cy: f64, radius: f64) -> Vec<(f64, f64)> {
    let sides = 48;
    let mut around = Vec::new();
    for s in 0..sides {
        let angle = 2.0 * fmath::PI * s as f64 / sides as f64;
        around.push((cx + radius * fmath::cos(angle), cy + radius * fmath::sin(angle)));
    }
    around
}

/// Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point.
fn classify(plane: &TracedPlane, t: &Tracer, query: usize, points: &[usize], labels: &[usize], k: usize) -> usize {
    let neighbours = k_nearest(plane, query, points, k);
    let farthest = points[*neighbours.last().unwrap()];
    let reach = squared_distance(plane, query, farthest).sqrt();
    plane.path("reach", &circle(plane.x(query), plane.y(query), reach), true, None);
    let marked: Vec<usize> = neighbours.iter().map(|&i| points[i]).collect();
    plane.mark_all(&marked, "idle");

    let mut votes = vec![0; labels.iter().max().unwrap() + 1];
    for &i in &neighbours {
        plane.probe(points[i]);
        votes[labels[i]] += 1;
        t.set(format!("votes for group {}", labels[i] + 1), votes[labels[i]]);
    }

    let mut winner = labels[neighbours[0]];
    for &i in &neighbours {
        // nearest first, so on equal votes the nearer class is kept
        if votes[labels[i]] > votes[winner] {
            winner = labels[i];
        }
    }
    plane.group(query, winner);
    winner
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_usize();
        let point = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(point, label);
        points.push(point);
        labels.push(label);
    }
    let query = plane.add_with(input["query"][0].as_f64(), input["query"][1].as_f64(), "query", "diamond");
    let k = input["k"].as_usize();
    t.set("k", k);
    classify(&plane, t, query, &points, &labels, k);
}
