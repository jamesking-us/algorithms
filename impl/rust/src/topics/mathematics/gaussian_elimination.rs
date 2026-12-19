//! Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.

use algoviz::prelude::*;

/// Exchange two equations. The system keeps the same solutions.
fn swap_rows(m: &mut TracedGrid, a: usize, b: usize) {
    for j in 0..m.cols() {
        let upper = m.value(a, j);
        let lower = m.value(b, j);
        m.set(a, j, lower);
        m.set(b, j, upper);
    }
}

/// The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1.
fn fraction_text(numerator: i64, denominator: i64) -> String {
    let (mut a, mut b) = (numerator.abs(), denominator.abs());
    while b != 0 {
        let rest = a % b;
        a = b;
        b = rest;
    }
    let sign = if (numerator < 0) != (denominator < 0) { -1 } else { 1 };
    let top = sign * (numerator.abs() / a);
    let bottom = denominator.abs() / a;
    if bottom == 1 { top.to_string() } else { format!("{top}/{bottom}") }
}

/// Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
///
/// Return the unknowns as fractions in lowest terms, or nothing if the equations do not have exactly one
/// solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
fn solve(m: &mut TracedGrid, names: &[String], t: &Tracer) -> Option<Vec<String>> {
    let n = m.rows();
    let mut previous = 1; // the pivot of the step before; every entry a step computes is divisible by it
    for k in 0..n {
        // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
        let mut pivot_row = k;
        let mut largest = m.get(k, k).abs();
        for i in k + 1..n {
            let size = m.get(i, k).abs();
            if size > largest {
                pivot_row = i;
                largest = size;
            }
        }
        if largest == 0 {
            for i in k..n {
                m.mark(i, k, "rejected");
            }
            t.note(format!("No equation is left to fix {}: the system does not have exactly one solution", names[k]));
            return None;
        }
        if pivot_row != k {
            t.note(format!(
                "Swap rows {} and {} to bring {} onto the diagonal",
                k + 1,
                pivot_row + 1,
                m.value(pivot_row, k)
            ));
            swap_rows(m, k, pivot_row);
        }
        m.mark(k, k, "pivot");
        let pivot = m.value(k, k);

        // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
        for i in k + 1..n {
            let factor = m.get(i, k);
            for j in k + 1..=n {
                let above = m.get(k, j);
                let here = m.get(i, j);
                m.set(i, j, (pivot * here - factor * above) / previous); // the division leaves no remainder
            }
            m.set(i, k, 0);
        }
        previous = pivot;
    }

    // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
    let common = m.value(n - 1, n - 1);
    let mut numerators = vec![0; n]; // unknown i is numerators[i] / common
    let mut solution = vec![String::new(); n];
    for i in (0..n).rev() {
        let mut total = common * m.get(i, n);
        for j in i + 1..n {
            total -= m.get(i, j) * numerators[j]; // move the unknowns already found to the right-hand side
        }
        numerators[i] = total / m.get(i, i); // again without remainder
        m.mark(i, i, "done");
        solution[i] = fraction_text(numerators[i], common);
        t.set(&names[i], &solution[i]);
    }
    Some(solution)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut m = t.grid("matrix", &input["system"]);
    let names = input["system"]["col_labels"].as_string_vec();
    solve(&mut m, &names, t);
}
