//! Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//!
//! Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
//! widest first, and the problem becomes a longest increasing subsequence weighted by height.

use std::cmp::Reverse;

use algoviz::prelude::*;

const HEIGHT: usize = 0; // the columns of the table
const WIDTH: usize = 1;
const DEPTH: usize = 2;
const BEST: usize = 3;

struct Rotation {
    height: i64,
    width: i64,
    depth: i64,
    name: String,
}

/// Each box three ways up, with width <= depth, widest base first.
/// The rotations of box A are called A1, A2 and A3.
fn rotations(boxes: &Json) -> Vec<Rotation> {
    let mut found = Vec::new();
    for b in 0..boxes.len() {
        let x = boxes[b][0].as_i64();
        let y = boxes[b][1].as_i64();
        let z = boxes[b][2].as_i64();
        let ways = [[x, y, z], [y, x, z], [z, x, y]];
        for (r, way) in ways.iter().enumerate() {
            let p = way[1];
            let q = way[2];
            found.push(Rotation {
                height: way[0],
                width: p.min(q),
                depth: p.max(q),
                name: format!("{}{}", (b'A' + b as u8) as char, r + 1),
            });
        }
    }
    // Stable: rotations with the same base keep the order in which they were made.
    found.sort_by_key(|r| Reverse((r.width, r.depth)));
    found
}

/// Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first.
fn box_stacking(table: &mut TracedGrid, t: &Tracer) -> Vec<usize> {
    let n = table.rows();
    let mut below: Vec<Option<usize>> = vec![None; n]; // the rotation under row i in its tallest stack, or none if it stands on the floor
    for i in 0..n {
        let height = table.get(i, HEIGHT);
        let width = table.get(i, WIDTH);
        let depth = table.get(i, DEPTH);
        let mut best = height; // on the floor
        for j in 0..i {
            // only rows above have a wider base
            let below_width = table.get(j, WIDTH);
            let below_depth = table.get(j, DEPTH);
            if below_width > width && below_depth > depth {
                let candidate = table.get(j, BEST) + height; // on top of the best stack ending in rotation j
                if candidate > best {
                    best = candidate;
                    below[i] = Some(j);
                }
            }
        }
        table.set(i, BEST, best);
    }

    let mut top = 0;
    for i in 1..n {
        if table.value(i, BEST) > table.value(top, BEST) {
            top = i;
        }
    }
    t.set("tallest", table.value(top, BEST));

    let mut stack = Vec::new();
    let mut k = Some(top);
    while let Some(row) = k {
        for c in 0..4 {
            table.mark(row, c, "path");
        }
        stack.push(row);
        k = below[row];
    }
    stack.reverse();
    stack
}

/// Draw the stack from the side: each box as a rectangle as wide as its base, centred.
fn draw(table: &TracedGrid, names: &[String], stack: &[usize], t: &Tracer) {
    let reach = table.value(stack[0], WIDTH) / 2 + 1; // the bottom box is the widest
    let plane = t.plane(
        "stack",
        &Json::object(vec![
            ("x_min", Json::from(-reach)),
            ("x_max", Json::from(reach)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(table.value(*stack.last().unwrap(), BEST))),
            ("x_label", Json::from("width")),
            ("y_label", Json::from("height")),
        ]),
    );
    let mut floor = 0;
    for &k in stack {
        let half = table.value(k, WIDTH) as f64 / 2.0;
        let top = floor + table.value(k, HEIGHT);
        let (bottom, upper) = (floor as f64, top as f64);
        plane.path(
            &names[k],
            &[(-half, bottom), (half, bottom), (half, upper), (-half, upper)],
            true,
            "path",
        );
        floor = top;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let found = rotations(&input["boxes"]);
    let mut values = Vec::new();
    let mut names_json = Vec::new();
    let mut names = Vec::new();
    for r in &found {
        values.push(Json::Array(vec![
            Json::from(r.height),
            Json::from(r.width),
            Json::from(r.depth),
            Json::Null,
        ]));
        names_json.push(Json::from(r.name.as_str()));
        names.push(r.name.clone());
    }
    let mut table = t.grid(
        "boxes",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::Array(names_json)),
            (
                "col_labels",
                Json::from(vec!["height", "width", "depth", "tallest stack"]),
            ),
        ]),
    );
    let stack = box_stacking(&mut table, t);
    draw(&table, &names, &stack, t);
}
