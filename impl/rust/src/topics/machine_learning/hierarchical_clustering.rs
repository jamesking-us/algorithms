//! Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.

use algoviz::prelude::*;

const LETTERS: &str = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

fn letter(i: usize) -> &'static str {
    &LETTERS[i..i + 1]
}

fn squared_distance(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(a) - plane.x(b);
    let dy = plane.y(a) - plane.y(b);
    dx * dx + dy * dy
}

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

/// Single linkage keeps the nearer of two distances, complete linkage the farther.
fn linked(linkage: &str, a: f64, b: f64) -> f64 {
    if linkage == "single" {
        return if b < a { b } else { a };
    }
    if a < b { b } else { a }
}

/// Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete.
fn beats(linkage: &str, distance: f64, best: f64) -> bool {
    if linkage == "single" { distance < best } else { distance > best }
}

/// The two points, one from each cluster, whose distance is the clusters' linkage distance.
fn witnesses(plane: &TracedPlane, linkage: &str, first: &[usize], second: &[usize]) -> (usize, usize) {
    let mut best = (first[0], second[0]);
    let mut best_distance = squared_distance(plane, first[0], second[0]);
    for &p in first {
        for &q in second {
            let distance = squared_distance(plane, p, q);
            if beats(linkage, distance, best_distance) {
                best = (p, q);
                best_distance = distance;
            }
        }
    }
    best
}

/// Merge clusters until `clusters` are left, and return them.
///
/// The table keeps the distance between every two clusters, in the row of the lower-numbered
/// one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
/// cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
fn agglomerate(
    plane: &TracedPlane,
    table: &mut TracedGrid,
    tree: &mut TracedNodes,
    t: &Tracer,
    points: &[usize],
    linkage: &str,
    clusters: i64,
) -> Vec<Vec<usize>> {
    let n = points.len();
    let mut members: Vec<Vec<usize>> = Vec::new();
    let mut roots: Vec<Option<Node>> = Vec::new();
    for i in 0..n {
        members.push(vec![points[i]]);
        roots.push(Some(tree.create_labelled(1, letter(i))));
    }
    let mut alive = vec![true; n];

    // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
    for i in 0..n {
        for j in i + 1..n {
            plane.pair(points[i], points[j]);
            table.set_real(i, j, squared_distance(plane, points[i], points[j]));
        }
    }

    let mut left = n as i64;
    let mut merges = 0;
    while left > clusters {
        // The closest two clusters still alive; the first such pair in reading order wins a tie.
        let mut best: Option<(usize, usize)> = None;
        for i in 0..n {
            for j in i + 1..n {
                if alive[i] && alive[j] && best.is_none_or(|(bi, bj)| table.real_value(i, j) < table.real_value(bi, bj))
                {
                    best = Some((i, j));
                }
            }
        }
        let (best_i, best_j) = best.unwrap();
        let distance = table.get_real(best_i, best_j);
        table.mark(best_i, best_j, "path");
        t.set("merge distance", distance);
        let (p, q) = witnesses(plane, linkage, &members[best_i], &members[best_j]);
        plane.pair(p, q);
        merges += 1;
        plane.path(&format!("merge {merges}"), &[(plane.x(p), plane.y(p)), (plane.x(q), plane.y(q))], false, None);

        let size = members[best_i].len() + members[best_j].len();
        let node = tree.create_labelled(size, &decimal(distance));
        tree.set_child(node, "a", roots[best_i]);
        tree.set_child(node, "b", roots[best_j]);
        roots[best_i] = Some(node);
        roots[best_j] = None;
        let moved = std::mem::take(&mut members[best_j]);
        members[best_i].extend(moved);
        alive[best_j] = false;
        left -= 1;

        // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
        for c in 0..n {
            if alive[c] && c != best_i {
                let to_i = table.get_real(best_i.min(c), best_i.max(c));
                let to_j = table.get_real(best_j.min(c), best_j.max(c));
                table.set_real(best_i.min(c), best_i.max(c), linked(linkage, to_i, to_j));
            }
        }
        for c in 0..n {
            if alive[c] || c == best_i {
                table.clear(best_j.min(c), best_j.max(c));
            }
        }
        table.mark(best_i, best_j, "idle");
    }

    let mut result: Vec<Vec<usize>> = Vec::new();
    for i in 0..n {
        if alive[i] {
            for &p in &members[i] {
                plane.group(p, result.len());
            }
            result.push(members[i].clone());
        }
    }
    result
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Closest pair");
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut names = Vec::new();
    for at in input["points"].as_array() {
        let name = letter(points.len());
        points.push(plane.add_with(at[0].as_f64(), at[1].as_f64(), name, "dot"));
        names.push(name);
    }
    let mut table = t.table("distances", &names, &names);
    let mut tree = t.nodes("dendrogram", "tree");
    let linkage = input["linkage"].as_str();
    t.set("linkage", linkage);
    agglomerate(&plane, &mut table, &mut tree, t, &points, linkage, input["clusters"].as_i64());
}
