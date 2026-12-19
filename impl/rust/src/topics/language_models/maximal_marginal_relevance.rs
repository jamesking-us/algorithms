//! Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
//! query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
//! similarity to the most similar candidate already picked.

use algoviz::prelude::*;

const NAMES: &[u8] = b"ABCDEFGHIJKLMNOP";
const RELEVANCE: usize = 0;
const REPEAT: usize = 1;
const SCORE: usize = 2;
const PICK: usize = 3;

fn name(i: usize) -> String {
    (NAMES[i] as char).to_string()
}

/// 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared).
fn similarity(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(a) - plane.x(b);
    let dy = plane.y(a) - plane.y(b);
    1.0 / (1.0 + dx * dx + dy * dy)
}

/// Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
///
/// `weight` is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
/// Of two candidates with equal scores the earlier is picked.
fn rerank(
    plane: &TracedPlane,
    table: &mut TracedGrid,
    query: usize,
    points: &[usize],
    weight: f64,
    k: usize,
) -> Vec<usize> {
    let count = points.len();
    let mut relevance = Vec::new();
    for (i, &point) in points.iter().enumerate() {
        plane.pair(query, point);
        relevance.push(similarity(plane, query, point));
        table.set_real(i, RELEVANCE, relevance[i]);
    }

    let mut picked: Vec<usize> = Vec::new();
    let mut taken = vec![false; count];
    while picked.len() < k && picked.len() < count {
        let mut best: Option<usize> = None;
        let mut best_score = 0.0;
        for i in 0..count {
            if taken[i] {
                continue;
            }
            // How much candidate i repeats what is already picked: its similarity to the closest pick.
            let mut repeat = 0.0;
            let mut closest: Option<usize> = None;
            for &p in &picked {
                let s = similarity(plane, points[i], points[p]);
                if closest.is_none() || s > repeat {
                    repeat = s;
                    closest = Some(p);
                }
            }
            if let Some(closest) = closest {
                plane.pair(points[i], points[closest]);
                table.set_real(i, REPEAT, repeat);
            }
            let score = weight * relevance[i] - (1.0 - weight) * repeat;
            table.set_real(i, SCORE, score);
            if best.is_none() || score > best_score {
                best = Some(i);
                best_score = score;
            }
        }
        let best = best.unwrap();
        picked.push(best);
        taken[best] = true;
        plane.mark(points[best], "path");
        table.set(best, PICK, picked.len());
        table.mark(best, PICK, "path");
    }
    picked
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("candidates", &input["plane"]);
    let candidates = input["candidates"].as_array();
    let count = candidates.len();
    let mut rows = Vec::new();
    for i in 0..count {
        rows.push(name(i));
    }
    let mut table = t.table("scores", &rows, &["relevance", "repeats a pick", "score", "pick"]);
    t.legend("path", "Picked");
    t.legend("target", "Query");
    let mut points = Vec::new();
    for (i, candidate) in candidates.iter().enumerate() {
        points.push(plane.add_with(candidate[0].as_f64(), candidate[1].as_f64(), name(i).as_str(), "dot"));
    }
    let query = plane.add_with(input["query"][0].as_f64(), input["query"][1].as_f64(), "q", "diamond");
    plane.mark(query, "target");
    let weight = input["lambda"].as_f64();
    let k = input["k"].as_usize();
    t.set("lambda", weight);
    t.set("k", k);
    let picked = rerank(&plane, &mut table, query, &points, weight, k);
    let mut names = String::new();
    for &i in &picked {
        names += if names.is_empty() { "" } else { ", " };
        names += &name(i);
    }
    t.set("picks", names);
}
