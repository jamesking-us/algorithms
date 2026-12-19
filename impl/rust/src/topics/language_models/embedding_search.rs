//! Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
//! vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.

use algoviz::prelude::*;

const NAMES: &[u8] = b"ABCDEFGHIJKLMNOP";
const DOT: usize = 0;
const LENGTH2: usize = 1;
const COSINE: usize = 2;
const RANK: usize = 3;

fn name(i: usize) -> String {
    (NAMES[i] as char).to_string()
}

/// Newton's method with a fixed number of steps, so that every language gets the same digits.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut root = if x > 1.0 { x } else { 1.0 };
    for _ in 0..40 {
        root = 0.5 * (root + x / root);
    }
    root
}

/// The cosine of the angle between two vectors, from their dot product and squared lengths.
fn cosine(dot: f64, length2: f64, query_length2: f64) -> f64 {
    if length2 * query_length2 <= 0.0 {
        return 0.0; // a vector of length zero points nowhere: call it unrelated
    }
    dot / square_root(length2 * query_length2)
}

/// Is vector a at a smaller angle to the query than vector b?
///
/// The query's length is the same on both sides, so this compares dot·|dot| / length², which is
/// the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
fn more_similar(dot_a: f64, length2_a: f64, dot_b: f64, length2_b: f64) -> bool {
    dot_a * dot_a.abs() * length2_b > dot_b * dot_b.abs() * length2_a
}

/// The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first.
fn top_k(plane: &TracedPlane, table: &mut TracedGrid, query: usize, points: &[usize], k: usize) -> Vec<usize> {
    let qx = plane.x(query);
    let qy = plane.y(query);
    let query_length2 = qx * qx + qy * qy;
    let mut dots = Vec::new();
    let mut lengths = Vec::new();
    let mut best: Vec<usize> = Vec::new();
    for (i, &point) in points.iter().enumerate() {
        plane.pair(query, point);
        let x = plane.x(point);
        let y = plane.y(point);
        let dot = qx * x + qy * y;
        let length2 = x * x + y * y;
        table.set_real(i, DOT, dot);
        table.set_real(i, LENGTH2, length2);
        table.set_real(i, COSINE, cosine(dot, length2, query_length2));
        dots.push(dot);
        lengths.push(if length2 > 0.0 { length2 } else { 1.0 });
        // Find where this vector belongs among the best found so far.
        let mut place = best.len();
        while place > 0 && more_similar(dot, lengths[i], dots[best[place - 1]], lengths[best[place - 1]]) {
            place -= 1;
        }
        if place < k {
            best.insert(place, i);
            plane.mark(point, "frontier");
            if best.len() > k {
                plane.mark(points[best[k]], "idle");
                best.pop();
            }
        }
    }
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("embeddings", &input["plane"]);
    let texts = input["texts"].as_array();
    let count = texts.len();
    let mut rows = Vec::new();
    for (i, text) in texts.iter().enumerate() {
        rows.push(format!("{}: {}", name(i), text["text"].as_str()));
    }
    let mut table = t.table("similarity", &rows, &["dot product", "length squared", "cosine", "rank"]);
    t.legend("frontier", "Among the k best so far");
    t.legend("path", "In the top k");
    t.legend("target", "Query");
    let mut points = Vec::new();
    for (i, text) in texts.iter().enumerate().take(count) {
        let x = text["vector"][0].as_f64();
        let y = text["vector"][1].as_f64();
        points.push(plane.add_with(x, y, name(i).as_str(), "dot"));
        plane.path(&format!("vector {}", name(i)), &[(0.0, 0.0), (x, y)], false, None);
    }
    let qx = input["query"]["vector"][0].as_f64();
    let qy = input["query"]["vector"][1].as_f64();
    let query = plane.add_with(qx, qy, "q", "diamond");
    plane.mark(query, "target");
    plane.path("query vector", &[(0.0, 0.0), (qx, qy)], false, "target");
    t.set("query", input["query"]["text"].as_str());
    let k = input["k"].as_usize();
    t.set("k", k);

    let best = top_k(&plane, &mut table, query, &points, k);
    let mut names = String::new();
    for (rank, &i) in best.iter().enumerate() {
        table.set(i, RANK, rank + 1);
        table.mark(i, RANK, "path");
        plane.mark(points[i], "path");
        plane.path(
            &format!("vector {}", name(i)),
            &[(0.0, 0.0), (plane.x(points[i]), plane.y(points[i]))],
            false,
            "path",
        );
        names += if rank > 0 { ", " } else { "" };
        names += &name(i);
    }
    t.set("top k", names);
}
