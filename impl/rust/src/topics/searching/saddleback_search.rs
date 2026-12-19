//! Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner.

use algoviz::prelude::*;

/// Return (row, column) of target in m, or (-1, -1) if it is absent.
/// Every row of m rises from left to right and every column rises from top to bottom.
fn saddleback_search(m: &TracedGrid, t: &Tracer, target: i64) -> (i64, i64) {
    t.set("target", target);
    let mut r: i64 = 0;
    let mut c = m.cols() as i64 - 1;
    while r < m.rows() as i64 && c >= 0 {
        let value = m.get(r, c);
        if value == target {
            m.mark(r, c, "path");
            return (r, c);
        }
        if value > target {
            // Everything below in this column is larger still: rule the column out.
            for below in r..m.rows() as i64 {
                m.mark(below, c, "rejected");
            }
            c -= 1;
        } else {
            // Everything to the left in this row is smaller still: rule the row out.
            for left in (0..=c).rev() {
                m.mark(r, left, "rejected");
            }
            r += 1;
        }
    }
    t.note("The search walked off the matrix: the target is not in it");
    (-1, -1)
}

pub fn run(input: &Json, t: &Tracer) {
    let m = t.grid("matrix", &input["matrix"]);
    saddleback_search(&m, t, input["target"].as_i64());
}
