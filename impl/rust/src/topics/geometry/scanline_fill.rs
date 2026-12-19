//! Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//!
//! An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
//! join the active edge list when their row comes and leave it after their top. Sorted by where
//! they cross the row, the active edges pair up: the pixels between the first and second are
//! inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
//! from one row to the next, kept as an exact fraction in integers.

use algoviz::prelude::*;

const LABELS: &[u8] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZ";

/// An edge crosses row y at x = num / dy, and num grows by dx from one row to the next.
struct Edge {
    y_max: i64,
    num: i64,
    dy: i64,
    dx: i64,
}

type Polygon = Vec<Vec<i64>>;

/// Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A.
fn edge_name(i: usize, n: usize) -> String {
    format!("{}{}", LABELS[i] as char, LABELS[(i + 1) % n] as char)
}

/// The smallest integer at least a / b, for a >= 0 and b > 0.
fn ceil_div(a: i64, b: i64) -> i64 {
    (a + b - 1).div_euclid(b)
}

/// File every edge that is not horizontal under its lowest row.
fn build_edge_table(table: &mut TracedBuckets, polygon: &Polygon, y_low: i64) -> Vec<Edge> {
    let mut edges = Vec::new();
    let n = polygon.len();
    for i in 0..n {
        let mut xa = polygon[i][0];
        let mut ya = polygon[i][1];
        let mut xb = polygon[(i + 1) % n][0];
        let mut yb = polygon[(i + 1) % n][1];
        if ya > yb {
            std::mem::swap(&mut xa, &mut xb);
            std::mem::swap(&mut ya, &mut yb);
        }
        edges.push(Edge { y_max: yb, num: xa * (yb - ya), dy: yb - ya, dx: xb - xa });
        if ya != yb {
            table.put_labelled(ya - y_low, i, &edge_name(i, n));
        }
    }
    edges
}

/// Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first.
fn comes_before(edges: &[Edge], a: usize, b: usize) -> bool {
    let ea = &edges[a];
    let eb = &edges[b];
    let xa = ea.num * eb.dy;
    let xb = eb.num * ea.dy;
    if xa != xb {
        return xa < xb;
    }
    let sa = ea.dx * eb.dy;
    let sb = eb.dx * ea.dy;
    if sa != sb {
        return sa < sb;
    }
    a < b
}

/// Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
/// left or bottom edge. Returns the number of pixels filled.
fn scanline_fill(
    pixels: &TracedGrid,
    table: &mut TracedBuckets,
    active_edges: &mut TracedGrid,
    t: &Tracer,
    polygon: &Polygon,
) -> i64 {
    let n = polygon.len();
    let mut y_low = polygon[0][1];
    let mut y_high = polygon[0][1];
    for corner in polygon {
        y_low = y_low.min(corner[1]);
        y_high = y_high.max(corner[1]);
    }
    let mut edges = build_edge_table(table, polygon, y_low);
    let mut rows = vec![0; n]; // each edge's row in the active edges table
    let mut count = 0;
    for i in 0..n {
        if edges[i].dy != 0 {
            rows[i] = count;
            count += 1;
        }
    }
    let mut active: Vec<usize> = Vec::new();
    let mut filled = 0;
    for y in y_low..y_high {
        t.set("y", y);
        // Edges whose lowest row this is join the active list.
        let bucket = y - y_low;
        while table.size(bucket) > 0 {
            let i = table.peek_key(bucket, 0) as usize;
            table.remove(bucket, 0);
            active.push(i);
            let row = rows[i];
            let e = &edges[i];
            active_edges.set_real(row, 0, e.num as f64 / e.dy as f64);
            active_edges.set_real(row, 1, e.dx as f64 / e.dy as f64);
            active_edges.set(row, 2, e.y_max);
        }
        // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
        for k in 1..active.len() {
            let mut j = k;
            while j > 0 && comes_before(&edges, active[j], active[j - 1]) {
                active.swap(j, j - 1);
                j -= 1;
            }
        }
        let order: Vec<String> = active.iter().map(|&i| edge_name(i, n)).collect();
        t.set("active edges", order.join(" "));
        // Fill between the first and second crossing, the third and fourth, and so on.
        let r = pixels.rows() as i64 - 1 - y;
        let mut k = 0;
        while k + 1 < active.len() {
            let left = &edges[active[k]];
            let right = &edges[active[k + 1]];
            active_edges.mark(rows[active[k]], 0, "active");
            active_edges.mark(rows[active[k + 1]], 0, "active");
            for x in ceil_div(left.num, left.dy)..ceil_div(right.num, right.dy) {
                pixels.mark(r, x, "done");
                filled += 1;
            }
            active_edges.mark(rows[active[k]], 0, "idle");
            active_edges.mark(rows[active[k + 1]], 0, "idle");
            k += 2;
        }
        // Edges whose top is the next row leave; the others step their crossing along.
        let mut still = Vec::new();
        for &i in &active {
            let row = rows[i];
            let e = &mut edges[i];
            if e.y_max == y + 1 {
                active_edges.clear(row, 0);
                active_edges.clear(row, 1);
                active_edges.clear(row, 2);
                active_edges.mark(row, 0, "rejected");
            } else {
                e.num += e.dx;
                active_edges.set_real(row, 0, e.num as f64 / e.dy as f64);
                still.push(i);
            }
        }
        active = still;
    }
    t.set("filled", filled);
    filled
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Corner");
    t.legend("done", "Filled");
    t.legend("active", "Span ends");
    t.legend("rejected", "Finished");
    let width = input["width"].as_i64();
    let height = input["height"].as_i64();
    let polygon: Polygon = input["polygon"].as_array().iter().map(|corner| corner.as_i64_vec()).collect();
    let n = polygon.len();
    let row_labels: Vec<String> = (0..height).rev().map(|y| y.to_string()).collect();
    let col_labels: Vec<String> = (0..width).map(|x| x.to_string()).collect();
    let pixels = t.table("pixels", &row_labels, &col_labels);
    for corner in &polygon {
        pixels.mark(height - 1 - corner[1], corner[0], "target");
    }
    let mut y_low = polygon[0][1];
    let mut y_high = polygon[0][1];
    for corner in &polygon {
        y_low = y_low.min(corner[1]);
        y_high = y_high.max(corner[1]);
    }
    let scanlines: Vec<String> = (y_low..y_high).map(|y| format!("y={y}")).collect();
    let mut table = t.labelled_buckets("edge table", y_high - y_low, &scanlines);
    let mut names = Vec::new();
    for i in 0..n {
        if polygon[i][1] != polygon[(i + 1) % n][1] {
            names.push(edge_name(i, n));
        }
    }
    let mut active_edges = t.table("active edges", &names, &["x", "dx/dy", "y max"]);
    scanline_fill(&pixels, &mut table, &mut active_edges, t, &polygon);
}
