//! Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
//! of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
//! cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
//! separate reads from a sorted index.

use algoviz::prelude::*;

// Columns of the encoding table.
const X_BIT: usize = 0;
const Y_BIT: usize = 1;
const Z_DIGIT: usize = 2;
const H_X: usize = 3;
const H_Y: usize = 4;
const H_DIGIT: usize = 5;

type Cell = (i64, i64);

/// Interleave the bits: x's bits go to the even positions, y's to the odd ones.
fn z_index(x: i64, y: i64, order: i64) -> i64 {
    let mut z = 0;
    for b in 0..order {
        z |= ((x >> b) & 1) << (2 * b);
        z |= ((y >> b) & 1) << (2 * b + 1);
    }
    z
}

/// The cell with Z index z: de-interleave the bits.
fn z_cell(z: i64, order: i64) -> Cell {
    let mut x = 0;
    let mut y = 0;
    for b in 0..order {
        x |= ((z >> (2 * b)) & 1) << b;
        y |= ((z >> (2 * b + 1)) & 1) << b;
    }
    (x, y)
}

/// Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it.
fn rotate(s: i64, x: &mut i64, y: &mut i64, rx: i64, ry: i64) {
    if ry == 0 {
        if rx == 1 {
            *x = s - 1 - *x;
            *y = s - 1 - *y;
        }
        std::mem::swap(x, y);
    }
}

/// Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
/// With a table, each level's bits and digit are shown in its row.
fn hilbert_index(mut x: i64, mut y: i64, order: i64, mut table: Option<&mut TracedGrid>) -> i64 {
    let n = 1 << order;
    let mut d = 0;
    let mut level = 0;
    let mut s = n / 2;
    while s > 0 {
        let rx = if (x & s) != 0 { 1 } else { 0 };
        let ry = if (y & s) != 0 { 1 } else { 0 };
        let digit = (3 * rx) ^ ry; // which quarter of the curve, 0 to 3, the cell is in at this level
        if let Some(table) = table.as_deref_mut() {
            table.set(level, H_X, rx);
            table.set(level, H_Y, ry);
            table.set(level, H_DIGIT, digit);
        }
        d += s * s * digit;
        rotate(n, &mut x, &mut y, rx, ry);
        level += 1;
        s /= 2;
    }
    d
}

/// The cell with Hilbert index d, built up from the lowest level.
fn hilbert_cell(d: i64, order: i64) -> Cell {
    let n = 1 << order;
    let mut x = 0;
    let mut y = 0;
    let mut t = d;
    let mut s = 1;
    while s < n {
        let rx = 1 & (t / 2);
        let ry = 1 & (t ^ rx);
        rotate(s, &mut x, &mut y, rx, ry);
        x += s * rx;
        y += s * ry;
        t /= 4;
        s *= 2;
    }
    (x, y)
}

fn cell_at(d: i64, order: i64, hilbert: bool) -> Cell {
    if hilbert { hilbert_cell(d, order) } else { z_cell(d, order) }
}

fn positions(cells: &[Cell]) -> Vec<(f64, f64)> {
    cells.iter().map(|&(x, y)| (x as f64, y as f64)).collect()
}

/// Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch.
fn draw(plane: &TracedPlane, order: i64, hilbert: bool) -> i64 {
    let n = 1 << order;
    let mut cells: Vec<Cell> = Vec::new();
    let mut jumps = 0;
    for d in 0..n * n {
        let cell = cell_at(d, order, hilbert);
        if let Some(&last) = cells.last()
            && (cell.0 - last.0).abs() + (cell.1 - last.1).abs() > 1
        {
            jumps += 1;
        }
        cells.push(cell);
        if d % 4 == 3 || d == n * n - 1 {
            plane.path("curve", &positions(&cells), false, "visited");
        }
    }
    jumps
}

/// Sorted indexes grouped into runs of consecutive numbers.
fn ranges(indexes: &[i64]) -> Vec<(i64, i64)> {
    let mut runs: Vec<(i64, i64)> = Vec::new();
    for &d in indexes {
        match runs.last_mut() {
            Some(last) if last.1 == d - 1 => last.1 = d,
            _ => runs.push((d, d)),
        }
    }
    runs
}

/// Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges.
fn query(plane: &TracedPlane, b: &[i64], order: i64, hilbert: bool, t: &Tracer) -> usize {
    let (x1, y1, x2, y2) = (b[0] as f64, b[1] as f64, b[2] as f64, b[3] as f64);
    plane.path(
        "query",
        &[(x1 - 0.5, y1 - 0.5), (x2 + 0.5, y1 - 0.5), (x2 + 0.5, y2 + 0.5), (x1 - 0.5, y2 + 0.5)],
        true,
        "frontier",
    );
    let mut indexes = Vec::new();
    for y in b[1]..=b[3] {
        for x in b[0]..=b[2] {
            indexes.push(if hilbert { hilbert_index(x, y, order, None) } else { z_index(x, y, order) });
        }
    }
    indexes.sort();
    let mut found = t.symbol_list(if hilbert { "Hilbert ranges" } else { "Z ranges" });
    let runs = ranges(&indexes);
    for (k, &(lo, hi)) in runs.iter().enumerate() {
        let mut cells = Vec::new();
        for d in lo..=hi {
            cells.push(cell_at(d, order, hilbert));
        }
        let mut points = positions(&cells);
        if points.len() == 1 {
            let (x, y) = points[0];
            points = vec![(x - 0.25, y), (x + 0.25, y)]; // a range of one cell is drawn as a short stroke
        }
        plane.path(&format!("range {}", k + 1), &points, false, "target");
        found.append(&if hi > lo { format!("{lo}-{hi}") } else { lo.to_string() });
    }
    runs.len()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Curve");
    t.legend("frontier", "Query");
    t.legend("target", "Range read");
    let order = input["order"].as_i64();
    let n: i64 = 1 << order;
    let px = input["point"][0].as_i64();
    let py = input["point"][1].as_i64();
    let spec = Json::object(vec![
        ("x_min", Json::from(-0.5)),
        ("x_max", Json::from(n as f64 - 0.5)),
        ("y_min", Json::from(-0.5)),
        ("y_max", Json::from(n as f64 - 0.5)),
        ("x_label", Json::from("x")),
        ("y_label", Json::from("y")),
    ]);
    let mut z_plane = t.plane("Z-order", &spec);
    let mut h_plane = t.plane("Hilbert", &spec);
    t.note(format!(
        "The grid is {n} by {n}. The Z-order curve visits the cells in the order of their interleaved bits"
    ));
    let z_jumps = draw(&z_plane, order, false);
    t.set("Z jumps", z_jumps);
    t.note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour");
    let h_jumps = draw(&h_plane, order, true);
    t.set("Hilbert jumps", h_jumps);
    z_plane.add_with(px, py, "P", "diamond");
    h_plane.add_with(px, py, "P", "diamond");
    let rows: Vec<String> = (0..order).rev().map(|b| format!("bit {b}")).collect();
    let mut table = t.table("encoding", &rows, &["x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"]);
    for level in 0..order {
        let b = order - 1 - level;
        let xb = (px >> b) & 1;
        let yb = (py >> b) & 1;
        table.set(level, X_BIT, xb);
        table.set(level, Y_BIT, yb);
        table.set(level, Z_DIGIT, 2 * yb + xb);
    }
    let z = z_index(px, py, order);
    t.set("Z index", z);
    t.note(format!(
        "P = ({px}, {py}). Its Z index is its digits read top to bottom, two bits each: {z}. The Hilbert digits come from the same bits after each level's rotation"
    ));
    let h = hilbert_index(px, py, order, Some(&mut table));
    t.set("Hilbert index", h);
    let b = input["query"].as_i64_vec();
    let z_ranges = query(&z_plane, &b, order, false, t);
    t.set("Z ranges", z_ranges);
    let h_ranges = query(&h_plane, &b, order, true, t);
    t.set("Hilbert ranges", h_ranges);
    let unit = if z_ranges == 1 { "range" } else { "ranges" };
    t.note(format!(
        "The query covers {} cells. Read from an index sorted along the curve, it takes {z_ranges} {unit} on the Z curve and {h_ranges} on the Hilbert curve",
        (b[2] - b[0] + 1) * (b[3] - b[1] + 1)
    ));
}
