//! QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//!
//! Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
//! Subtract from every later column its component along q1, recording the amounts in the first row of R.
//! What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
//! is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
//! less orthogonality to rounding than the classical form, which projects each column onto all earlier q
//! at once.

use algoviz::prelude::*;

const EPSILON: f64 = 1e-9; // a column shorter than this, once the earlier directions are removed, counts as zero

/// The square root by Newton's iteration.
///
/// Written out, with a fixed number of steps, so that all four languages of this site compute
/// exactly the same digits. In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// Draw column k of q as an arrow from the origin (only when the columns live in the plane).
fn show_column(plane: Option<&TracedPlane>, q: &TracedGrid, k: usize, state: &str) {
    if let Some(plane) = plane {
        plane.path(&format!("column {}", k + 1), &[(0.0, 0.0), (q.real_value(0, k), q.real_value(1, k))], false, state);
    }
}

/// Factor in place: q holds A on entry and Q on return, and r receives R.
///
/// Return false if the columns are linearly dependent, so that some column has nothing left once the
/// directions before it are removed.
fn gram_schmidt(q: &mut TracedGrid, r: &mut TracedGrid, plane: Option<&TracedPlane>, t: &Tracer) -> bool {
    let m = q.rows();
    let n = q.cols();
    for k in 0..n {
        // The length of what is left of column k.
        let mut total = 0.0;
        for i in 0..m {
            let entry = q.get_real(i, k);
            total += entry * entry;
        }
        let length = square_root(total);
        r.set_real(k, k, length);
        if length < EPSILON {
            r.mark(k, k, "rejected");
            t.note(format!("Column {} is a combination of the columns before it: nothing is left to scale", k + 1));
            return false;
        }
        for i in 0..m {
            let entry = q.get_real(i, k);
            q.set_real(i, k, entry / length);
        }
        for i in 0..m {
            q.mark(i, k, "done");
        }
        show_column(plane, q, k, "done");
        // Remove the direction q_k from every later column, recording how much of it each had.
        for j in k + 1..n {
            let mut dot = 0.0;
            for i in 0..m {
                let unit = q.real_value(i, k);
                let entry = q.get_real(i, j);
                dot += unit * entry;
            }
            r.set_real(k, j, dot);
            for i in 0..m {
                let unit = q.real_value(i, k);
                let entry = q.real_value(i, j);
                q.set_real(i, j, entry - dot * unit);
            }
            show_column(plane, q, j, "active");
        }
    }
    true
}

/// Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
/// distance of any entry from the identity's.
fn check_orthonormal(q: &TracedGrid, product: &mut TracedGrid) -> f64 {
    let m = q.rows();
    let n = q.cols();
    let mut worst: f64 = 0.0;
    for a in 0..n {
        for b in 0..n {
            let mut dot = 0.0;
            for i in 0..m {
                dot += q.real_value(i, a) * q.real_value(i, b);
            }
            product.set_real(a, b, dot);
            let expected = if a == b { 1.0 } else { 0.0 };
            worst = worst.max((dot - expected).abs());
        }
    }
    worst
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Orthonormal");
    let matrix = &input["matrix"];
    let m = matrix.len();
    let n = matrix[0].len();
    let mut columns = Vec::new();
    let mut row_list = Vec::new();
    for i in 0..m {
        row_list.push((i + 1).to_string());
    }
    for j in 0..n {
        columns.push((j + 1).to_string());
    }
    let spec = Json::object(vec![
        ("values", matrix.clone()),
        ("row_labels", Json::from(&row_list)),
        ("col_labels", Json::from(&columns)),
    ]);
    t.grid("A", &spec);
    let mut q = t.grid("Q", &spec);
    let mut r = t.table("R", &columns, &columns);
    for i in 0..n {
        for j in 0..i {
            r.set_real(i, j, 0.0); // R is upper triangular: nothing below the diagonal
        }
    }
    let mut plane = None;
    if m == 2 && input.contains("plane") {
        let p = plane.insert(t.plane("columns", &input["plane"]));
        for j in 0..n {
            p.path(
                &format!("A column {}", j + 1),
                &[(0.0, 0.0), (matrix[0][j].as_f64(), matrix[1][j].as_f64())],
                false,
                None,
            );
            show_column(Some(p), &q, j, "active");
        }
    }
    if gram_schmidt(&mut q, &mut r, plane.as_ref(), t) {
        let mut product = t.table("QᵀQ", &columns, &columns);
        let worst = check_orthonormal(&q, &mut product);
        t.set("largest error in QᵀQ", worst);
        t.note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR");
    }
}
