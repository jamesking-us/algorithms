//! LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//!
//! Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
//! used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
//! is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
//! by Ux = y (back substitution). A second right-hand side costs only the two substitutions.

use algoviz::prelude::*;

const EPSILON: f64 = 1e-9; // a pivot smaller than this counts as zero

/// Exchange the first `columns` entries of rows a and b.
fn swap_rows(m: &mut TracedGrid, a: usize, b: usize, columns: usize) {
    for j in 0..columns {
        let upper = m.real_value(a, j);
        let lower = m.real_value(b, j);
        m.set_real(a, j, lower);
        m.set_real(b, j, upper);
    }
}

/// Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
/// Return false if the matrix is singular (no pivot can be found for some column).
fn decompose(u: &mut TracedGrid, l: &mut TracedGrid, order: &mut TracedArray, t: &Tracer) -> bool {
    let n = u.rows();
    for i in 0..n {
        l.set_real(i, i, 1.0); // Doolittle's choice: L has ones on its diagonal
    }
    for k in 0..n {
        // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
        let mut pivot_row = k;
        let mut largest = u.get_real(k, k).abs();
        for i in k + 1..n {
            let size = u.get_real(i, k).abs();
            if size > largest {
                pivot_row = i;
                largest = size;
            }
        }
        if largest < EPSILON {
            for i in k..n {
                u.mark(i, k, "rejected");
            }
            t.note(format!(
                "Column {} has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal",
                k + 1
            ));
            return false;
        }
        if pivot_row != k {
            t.note(format!("Swap rows {} and {}, in U and in the part of L already filled", k + 1, pivot_row + 1));
            swap_rows(u, k, pivot_row, n);
            swap_rows(l, k, pivot_row, k);
            order.swap(k, pivot_row);
        }
        u.mark(k, k, "pivot");
        let pivot = u.real_value(k, k);
        // Clear column k below the pivot, and remember each multiplier in L.
        for i in k + 1..n {
            let factor = u.get_real(i, k) / pivot;
            l.set_real(i, k, factor);
            for j in k + 1..n {
                let above = u.get_real(k, j);
                let here = u.get_real(i, j);
                u.set_real(i, j, here - factor * above);
            }
            u.set_real(i, k, 0.0);
        }
        u.mark(k, k, "done");
    }
    true
}

/// Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in.
fn solve(u: &TracedGrid, l: &TracedGrid, order: &TracedArray, vectors: &mut TracedGrid) -> Vec<f64> {
    let n = u.rows();
    for i in 0..n {
        let source = order.get(i) - 1;
        let entry = vectors.get_real(source, 0);
        vectors.set_real(i, 1, entry); // Pb: b in the pivoted order
    }
    // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
    for i in 0..n {
        let mut total = vectors.get_real(i, 1);
        for j in 0..i {
            let entry = l.get_real(i, j);
            let known = vectors.get_real(j, 2);
            total -= entry * known;
        }
        vectors.set_real(i, 2, total);
    }
    // Back substitution, Ux = y, bottom row first.
    let mut x = vec![0.0; n];
    for i in (0..n).rev() {
        let mut total = vectors.get_real(i, 2);
        for j in i + 1..n {
            let entry = u.get_real(i, j);
            let known = vectors.get_real(j, 3);
            total -= entry * known;
        }
        x[i] = total / u.get_real(i, i);
        vectors.set_real(i, 3, x[i]);
        vectors.mark(i, 3, "done");
    }
    x
}

pub fn run(input: &Json, t: &Tracer) {
    let matrix = &input["matrix"];
    let n = matrix.len();
    let mut labels = Vec::new();
    let mut equations = Vec::new();
    for i in 0..n {
        labels.push((i + 1).to_string());
        equations.push(i as i64 + 1);
    }
    let mut u = t.grid(
        "U",
        &Json::object(vec![
            ("values", matrix.clone()),
            ("row_labels", Json::from(&labels)),
            ("col_labels", Json::from(&labels)),
        ]),
    );
    let mut l = t.table("L", &labels, &labels);
    let mut order = t.array("order", equations);
    let mut vectors = t.table("vectors", &labels, &["b", "Pb", "y", "x"]);
    for i in 0..n {
        vectors.set_real(i, 0, input["b"][i].as_f64());
    }
    if decompose(&mut u, &mut l, &mut order, t) {
        solve(&u, &l, &order, &mut vectors);
    }
}
