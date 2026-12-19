//! Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.

use algoviz::prelude::*;

/// Return (side, row, col): the side of a largest all-1 square and the cell at its bottom-right corner.
fn maximal_square(matrix: &TracedGrid, t: &Tracer) -> (i64, i64, i64) {
    let rows = matrix.rows();
    let cols = matrix.cols();
    let row_labels: Vec<String> = (0..rows).map(|r| r.to_string()).collect();
    let col_labels: Vec<String> = (0..cols).map(|c| c.to_string()).collect();
    let mut side = t.table("side", &row_labels, &col_labels);
    let mut best = 0;
    let mut best_r: i64 = -1;
    let mut best_c: i64 = -1;
    for r in 0..rows {
        for c in 0..cols {
            if matrix.get(r, c) == 0 {
                side.set(r, c, 0); // no square can end on a 0
                continue;
            }
            if r == 0 || c == 0 {
                side.set(r, c, 1); // on the top or left edge only the 1 by 1 square fits
            } else {
                let up = side.get(r - 1, c);
                let left = side.get(r, c - 1);
                let diagonal = side.get(r - 1, c - 1);
                // The square ending here is one bigger than the smallest of the three it overlaps.
                side.set(r, c, 1 + up.min(left).min(diagonal));
            }
            if side.value(r, c) > best {
                best = side.value(r, c);
                best_r = r as i64;
                best_c = c as i64;
                t.set("largest side", best);
            }
        }
    }

    if best == 0 {
        t.note("The matrix holds no 1: there is no square");
        return (0, -1, -1);
    }
    side.mark(best_r, best_c, "done");
    for r in best_r - best + 1..=best_r {
        for c in best_c - best + 1..=best_c {
            matrix.mark(r, c, "path");
        }
    }
    (best, best_r, best_c)
}

pub fn run(input: &Json, t: &Tracer) {
    let matrix = t.grid("matrix", &input["matrix"]);
    maximal_square(&matrix, t);
}
