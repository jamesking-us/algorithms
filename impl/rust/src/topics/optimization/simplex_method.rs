//! Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.

use algoviz::prelude::*;

const EPSILON: f64 = 1e-9; // entries closer to zero than this count as zero
const NAMES: [&str; 2] = ["x", "y"];

type Points = Vec<(f64, f64)>;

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

/// A constraint as text, such as "x + 2y <= 8".
fn describe(a: f64, b: f64, rhs: f64) -> String {
    let mut text = String::new();
    let coefficients = [a, b];
    for k in 0..2 {
        let coefficient = coefficients[k];
        if coefficient == 0.0 {
            continue;
        }
        if !text.is_empty() {
            text += if coefficient < 0.0 { " - " } else { " + " };
        } else if coefficient < 0.0 {
            text += "-";
        }
        if coefficient.abs() != 1.0 {
            text += &decimal(coefficient.abs());
        }
        text += NAMES[k];
    }
    format!("{text} <= {}", decimal(rhs))
}

/// Two points on the line a·x + b·y = rhs, on opposite edges of the plane.
fn line(plane: &TracedPlane, a: f64, b: f64, rhs: f64) -> Points {
    if b.abs() >= a.abs() {
        return vec![(plane.x_min(), (rhs - a * plane.x_min()) / b), (plane.x_max(), (rhs - a * plane.x_max()) / b)];
    }
    vec![((rhs - b * plane.y_min()) / a, plane.y_min()), ((rhs - b * plane.y_max()) / a, plane.y_max())]
}

/// The part of a convex polygon where a·x + b·y <= rhs (one step of Sutherland-Hodgman clipping).
fn clip(polygon: &Points, a: f64, b: f64, rhs: f64) -> Points {
    let mut kept = Vec::new();
    for k in 0..polygon.len() {
        let (px, py) = polygon[k];
        let (qx, qy) = polygon[(k + 1) % polygon.len()];
        let p_over = a * px + b * py - rhs; // how far each end is past the line; <= 0 is inside
        let q_over = a * qx + b * qy - rhs;
        if p_over <= 0.0 {
            kept.push((px, py));
        }
        if (p_over <= 0.0) != (q_over <= 0.0) {
            // Where the edge from p to q crosses the line.
            // One end is inside and one is not, so p_over - q_over is never 0.
            let share = p_over / (p_over - q_over);
            kept.push((px + share * (qx - px), py + share * (qy - py)));
        }
    }
    kept
}

/// The tableau of a problem "maximise c·(x, y) subject to A·(x, y) <= b, x >= 0, y >= 0", with b >= 0.
///
/// One row per constraint and a last row for the objective, z; one column each for x and y,
/// one slack column per constraint, and the right-hand side. Starting with every slack basic
/// puts the walk at the corner (0, 0).
struct Simplex {
    tableau: TracedGrid,
    t: Tracer,
    m: usize,
    rhs: usize, // the column of the right-hand side
    basis: Vec<usize>,
}

impl Simplex {
    fn new(mut tableau: TracedGrid, t: &Tracer, constraints: &Json, objective: &Json) -> Simplex {
        let m = constraints.len();
        let rhs = m + 2;
        let basis: Vec<usize> = (0..m).map(|r| 2 + r).collect(); // which variable each row solves for: slack r to begin with
        for r in 0..m {
            for c in 0..=rhs {
                let mut value = 0.0;
                if c < 2 {
                    value = constraints[r][c].as_f64();
                } else if c == 2 + r {
                    value = 1.0;
                } else if c == rhs {
                    value = constraints[r][2].as_f64();
                }
                tableau.set_real(r, c, value);
            }
        }
        // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
        for c in 0..=rhs {
            tableau.set_real(m, c, if c < 2 { 0.0 - objective[c].as_f64() } else { 0.0 });
        }
        Simplex { tableau, t: t.clone(), m, rhs, basis }
    }

    fn variable(&self, c: usize) -> String {
        if c < 2 { NAMES[c].to_string() } else { format!("s{}", c - 1) }
    }

    fn basis_names(&self) -> String {
        let mut text = String::new();
        for (r, &b) in self.basis.iter().enumerate() {
            if r > 0 {
                text += ", ";
            }
            text += &self.variable(b);
        }
        text
    }

    /// Where the walk is: each basic variable equals its row's right-hand side, the others are 0.
    fn corner(&self) -> (f64, f64) {
        let mut at = [0.0, 0.0];
        for r in 0..self.m {
            if self.basis[r] < 2 {
                at[self.basis[r]] = self.tableau.real_value(r, self.rhs);
            }
        }
        (at[0], at[1])
    }

    /// The column with the most negative entry in the objective row (Dantzig's rule), or None if none is negative.
    fn entering(&self) -> Option<usize> {
        let mut best = None;
        let mut lowest = -EPSILON;
        for c in 0..self.rhs {
            let value = self.tableau.get_real(self.m, c);
            if value < lowest {
                best = Some(c);
                lowest = value;
            }
        }
        best
    }

    /// The ratio test: the row that limits how far the entering variable can grow, or None if nothing does.
    ///
    /// Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
    /// equal limits the upper row wins.
    fn leaving(&self, column: usize) -> Option<usize> {
        let mut best = None;
        let mut smallest = 0.0;
        for r in 0..self.m {
            let entry = self.tableau.get_real(r, column);
            if entry > EPSILON {
                let ratio = self.tableau.get_real(r, self.rhs) / entry;
                self.t.set("ratio", ratio);
                if best.is_none() || ratio < smallest {
                    best = Some(r);
                    smallest = ratio;
                }
            }
        }
        best
    }

    /// Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row.
    fn pivot(&mut self, row: usize, column: usize) {
        self.tableau.mark(row, column, "pivot");
        let p = self.tableau.real_value(row, column);
        for c in 0..=self.rhs {
            let v = self.tableau.real_value(row, c) / p;
            self.tableau.set_real(row, c, v);
        }
        for r in 0..=self.m {
            let factor = self.tableau.real_value(r, column);
            if r == row || factor == 0.0 {
                continue;
            }
            for c in 0..=self.rhs {
                let v = self.tableau.real_value(r, c) - factor * self.tableau.real_value(row, c);
                self.tableau.set_real(r, c, v);
            }
        }
        self.tableau.mark(row, column, "idle");
        self.basis[row] = column;
        self.t.set("basis", self.basis_names());
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let constraints = &input["constraints"];
    let objective = &input["objective"];
    let m = constraints.len();
    let mut plane = t.plane("feasible region", &input["plane"]);

    // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
    let mut region: Points = vec![
        (plane.x_min(), plane.y_min()),
        (plane.x_max(), plane.y_min()),
        (plane.x_max(), plane.y_max()),
        (plane.x_min(), plane.y_max()),
    ];
    region = clip(&region, -1.0, 0.0, 0.0);
    region = clip(&region, 0.0, -1.0, 0.0);
    for constraint in constraints.as_array() {
        let a = constraint[0].as_f64();
        let b = constraint[1].as_f64();
        let rhs = constraint[2].as_f64();
        region = clip(&region, a, b, rhs);
        plane.path(&describe(a, b, rhs), &line(&plane, a, b, rhs), false, None);
    }
    plane.path("feasible region", &region, true, "done");

    let mut rows = Vec::new();
    let mut columns = vec!["x".to_string(), "y".to_string()];
    for r in 0..m {
        rows.push(format!("row {}", r + 1));
        columns.push(format!("s{}", r + 1));
    }
    rows.push("z".to_string());
    columns.push("rhs".to_string());
    let tableau = t.table("tableau", &rows, &columns);
    let mut simplex = Simplex::new(tableau, t, constraints, objective);
    t.set("basis", simplex.basis_names());
    let corner = plane.add_with(0.0, 0.0, "corner", "diamond");
    plane.path("route", &[(0.0, 0.0)], false, "path");
    // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
    let c1 = objective[0].as_f64();
    let c2 = objective[1].as_f64();
    plane.path("objective", &line(&plane, c1, c2, 0.0), false, "frontier");
    t.set("z", 0.0);

    let max_pivots = input["max_pivots"].as_i64();
    for pivots in 0..=max_pivots {
        let Some(column) = simplex.entering() else {
            t.note(
                "No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal",
            );
            plane.mark(corner, "done");
            return;
        };
        if pivots == max_pivots {
            t.note(format!("Stopped at the limit of {pivots} pivots"));
            return;
        }
        t.set("entering", simplex.variable(column));
        let row = simplex.leaving(column);
        t.set("ratio", Json::Null);
        let Some(row) = row else {
            // Nothing limits the entering variable: increase it for ever along this edge.
            let (x, y) = simplex.corner();
            let mut dx = if column == 0 { 1.0 } else { 0.0 };
            let mut dy = if column == 1 { 1.0 } else { 0.0 };
            for r in 0..m {
                if simplex.basis[r] < 2 {
                    let change = -simplex.tableau.real_value(r, column);
                    if simplex.basis[r] == 0 {
                        dx = change;
                    } else {
                        dy = change;
                    }
                }
            }
            let reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
            plane.path("unbounded edge", &[(x, y), (x + dx * reach, y + dy * reach)], false, "rejected");
            plane.mark(corner, "rejected");
            t.note(format!(
                "No row limits {}: the objective grows without bound along this edge",
                simplex.variable(column)
            ));
            return;
        };
        t.set("leaving", simplex.variable(simplex.basis[row]));
        simplex.pivot(row, column);
        let (x, y) = simplex.corner();
        plane.move_to(corner, x, y);
        plane.extend("route", x, y);
        let z = simplex.tableau.real_value(m, simplex.rhs);
        plane.path("objective", &line(&plane, c1, c2, z), false, "frontier");
        t.set("z", z);
    }
}
