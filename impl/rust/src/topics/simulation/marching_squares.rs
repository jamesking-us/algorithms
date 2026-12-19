//! Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//!
//! The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
//! level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
//! bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
//! them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
//! two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
//! the inside corners join through the middle of the cell.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum Edge {
    Top,
    Right,
    Bottom,
    Left,
}

use self::Edge::{Bottom, Left, Right, Top};

type Values = Vec<Vec<i64>>;

/// The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
/// `segments` swaps them when the middle is inside.
const CASES: [&[(Edge, Edge)]; 16] = [
    &[],
    &[(Left, Bottom)],
    &[(Bottom, Right)],
    &[(Left, Right)],
    &[(Top, Right)],
    &[(Left, Bottom), (Top, Right)],
    &[(Top, Bottom)],
    &[(Left, Top)],
    &[(Left, Top)],
    &[(Top, Bottom)],
    &[(Left, Top), (Bottom, Right)],
    &[(Top, Right)],
    &[(Left, Right)],
    &[(Bottom, Right)],
    &[(Left, Bottom)],
    &[],
];

/// The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1.
fn case_number(values: &Values, r: usize, c: usize, level: f64) -> usize {
    let mut number = 0;
    if values[r][c] as f64 >= level {
        number += 8;
    }
    if values[r][c + 1] as f64 >= level {
        number += 4;
    }
    if values[r + 1][c + 1] as f64 >= level {
        number += 2;
    }
    if values[r + 1][c] as f64 >= level {
        number += 1;
    }
    number
}

/// The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners, which
/// cuts off the two outside corners instead.
fn segments(values: &Values, r: usize, c: usize, number: usize, level: f64) -> &'static [(Edge, Edge)] {
    if number == 5 || number == 10 {
        let middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c];
        if middle as f64 >= 4.0 * level {
            return CASES[15 - number];
        }
    }
    CASES[number]
}

/// Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j) of
/// the grid is at x = j, y = rows - i, so the picture is the right way up.
fn crossing(values: &Values, rows: usize, r: usize, c: usize, edge: Edge, level: f64) -> (f64, f64) {
    let (mut r1, mut c1, mut r2, mut c2) = (r, c, r + 1, c); // the left edge
    if edge == Top {
        r2 = r;
        c2 = c + 1;
    } else if edge == Right {
        c1 = c + 1;
        c2 = c + 1;
    } else if edge == Bottom {
        r1 = r + 1;
        c2 = c + 1;
    }
    let a = values[r1][c1];
    let b = values[r2][c2];
    let t = (level - a as f64) / (b - a) as f64;
    let rows = rows as i64;
    let (r1, c1, r2, c2) = (r1 as i64, c1 as i64, r2 as i64, c2 as i64);
    (c1 as f64 + t * (c2 - c1) as f64, (rows - r1) as f64 + t * ((rows - r2) - (rows - r1)) as f64)
}

/// Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces.
fn marching_squares(plane: &TracedPlane, cases: &mut TracedGrid, t: &Tracer, values: &Values, level: f64) -> i64 {
    let rows = values.len() - 1;
    let cols = values[0].len() - 1;
    let mut pieces = 0;
    for r in 0..rows {
        for c in 0..cols {
            let (x, top, bottom) = (c as f64, (rows - r) as f64, (rows - r - 1) as f64);
            plane.path("cell", &[(x, top), (x + 1.0, top), (x + 1.0, bottom), (x, bottom)], true, "active");
            let number = case_number(values, r, c, level);
            cases.set(r, c, number);
            for &(edge1, edge2) in segments(values, r, c, number, level) {
                pieces += 1;
                plane.path(
                    &format!("piece {pieces}"),
                    &[crossing(values, rows, r, c, edge1, level), crossing(values, rows, r, c, edge2, level)],
                    false,
                    "path",
                );
            }
        }
    }
    plane.path("cell", &[], false, None);
    t.set("pieces", pieces);
    pieces
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Inside (at or above the level)");
    t.legend("active", "Cell being cased");
    t.legend("path", "Contour");
    let mut values: Values = Vec::new();
    for row in input["values"].as_array() {
        values.push(row.as_i64_vec());
    }
    let level = input["level"].as_f64();
    let rows = values.len() - 1;
    let cols = values[0].len() - 1;
    let mut plane = t.plane(
        "field",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(cols)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(rows)),
        ]),
    );
    plane.set_field(cols + 1, rows + 1, |x, y| values[rows - y as usize][x as usize] as f64, false);
    let mut inside = Vec::new();
    for i in 0..=rows {
        for j in 0..=cols {
            let point = plane.add_with(j, rows - i, values[i][j].to_string().as_str(), "dot");
            if values[i][j] as f64 >= level {
                inside.push(point);
            }
        }
    }
    plane.mark_all(&inside, "done");
    let mut lines = Vec::new();
    for _ in 0..rows {
        lines.push(Json::from(".".repeat(cols)));
    }
    let mut cases = t.grid("cases", &Json::object(vec![("cells", Json::Array(lines))]));
    t.set("level", level);
    marching_squares(&plane, &mut cases, t, &values, level);
}
