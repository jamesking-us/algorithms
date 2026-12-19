//! Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//!
//! The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
//! are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
//! change; W itself is never written.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

/// The matrix applied to a vector.
fn times(matrix: &Matrix, x: &Vector) -> Vector {
    let mut result = Vec::new();
    for row in matrix {
        let mut total = 0.0;
        for j in 0..x.len() {
            total += row[j] * x[j];
        }
        result.push(total);
    }
    result
}

/// The update B·A as a full matrix: every row of B against every column of A.
fn product(b: &Matrix, a: &Matrix) -> Matrix {
    let mut result = Vec::new();
    for b_row in b {
        let mut row = Vec::new();
        for j in 0..a[0].len() {
            let mut total = 0.0;
            for k in 0..a.len() {
                total += b_row[k] * a[k][j];
            }
            row.push(total);
        }
        result.push(row);
    }
    result
}

/// The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too.
struct Adapter {
    a: Matrix,
    b: Matrix,
    frozen: Matrix,
}

impl Adapter {
    fn new(frozen: Matrix, rank: usize, prng: &mut Prng) -> Adapter {
        let outputs = frozen.len();
        let inputs = frozen[0].len();
        let mut a = Vec::new();
        for _ in 0..rank {
            let mut row = Vec::new();
            for _ in 0..inputs {
                let draw = prng.next_double();
                row.push((draw - 0.5) * 0.6);
            }
            a.push(row);
        }
        let b = vec![vec![0.0; rank]; outputs];
        Adapter { a, b, frozen }
    }

    /// The layer's output W·x + B·(A·x), and A·x, which the slopes need.
    fn forward(&self, x: &Vector) -> (Vector, Vector) {
        let squeezed = times(&self.a, x);
        let base = times(&self.frozen, x);
        let extra = times(&self.b, &squeezed);
        let mut out = Vec::new();
        for i in 0..base.len() {
            out.push(base[i] + extra[i]);
        }
        (out, squeezed)
    }

    /// Half the squared error, averaged over the examples.
    fn loss(&self, xs: &Matrix, ys: &Matrix) -> f64 {
        let mut total = 0.0;
        for n in 0..xs.len() {
            let out = self.forward(&xs[n]).0;
            for i in 0..out.len() {
                total += (out[i] - ys[n][i]) * (out[i] - ys[n][i]);
            }
        }
        total / (2 * xs.len()) as f64
    }

    /// One step of gradient descent on A and B. No slope is computed for W: it is frozen.
    fn step(&mut self, xs: &Matrix, ys: &Matrix, rate: f64) {
        let rank = self.a.len();
        let count = xs.len() as f64;
        let mut slope_a = vec![vec![0.0; self.a[0].len()]; rank];
        let mut slope_b = vec![vec![0.0; rank]; self.b.len()];
        for n in 0..xs.len() {
            let (out, squeezed) = self.forward(&xs[n]);
            let mut error = Vec::new();
            for i in 0..out.len() {
                error.push(out[i] - ys[n][i]);
            }
            for i in 0..error.len() {
                for k in 0..rank {
                    slope_b[i][k] += error[i] * squeezed[k];
                }
            }
            for k in 0..rank {
                let mut back = 0.0; // the error as seen through column k of B
                for i in 0..error.len() {
                    back += self.b[i][k] * error[i];
                }
                for j in 0..xs[n].len() {
                    slope_a[k][j] += back * xs[n][j];
                }
            }
        }
        for k in 0..rank {
            for j in 0..self.a[k].len() {
                self.a[k][j] -= rate * slope_a[k][j] / count;
            }
        }
        for i in 0..self.b.len() {
            for k in 0..rank {
                self.b[i][k] -= rate * slope_b[i][k] / count;
            }
        }
    }
}

/// The labels 1, 2, ... for the rows or columns of a table.
fn numbered(count: usize) -> Vec<String> {
    (0..count).map(|k| (k + 1).to_string()).collect()
}

fn show(table: &mut TracedGrid, values: &Matrix) {
    for (r, row) in values.iter().enumerate() {
        for (c, &value) in row.iter().enumerate() {
            table.set_real(r, c, value);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let frozen_table = t.grid("W (frozen)", &input["frozen"]);
    let wanted_table = t.grid("wanted change", &input["wanted"]);
    let outputs = frozen_table.rows();
    let inputs = frozen_table.cols();
    let mut frozen: Matrix = Vec::new();
    let mut wanted: Matrix = Vec::new();
    let mut goal: Matrix = Vec::new(); // the matrix the fine-tuning should reach: W + the wanted change
    for r in 0..outputs {
        frozen.push(Vec::new());
        wanted.push(Vec::new());
        goal.push(Vec::new());
        for c in 0..inputs {
            frozen[r].push(frozen_table.real_value(r, c));
            wanted[r].push(wanted_table.real_value(r, c));
            goal[r].push(frozen[r][c] + wanted[r][c]);
        }
    }
    let rank = input["rank"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut model = Adapter::new(frozen, rank, &mut prng);

    // The task: examples whose targets come from the goal.
    let mut xs: Matrix = Vec::new();
    let mut ys: Matrix = Vec::new();
    for _ in 0..input["examples"].as_i64() {
        let mut x = Vec::new();
        for _ in 0..inputs {
            let draw = prng.next_double();
            x.push(draw * 2.0 - 1.0);
        }
        ys.push(times(&goal, &x));
        xs.push(x);
    }

    let mut update_table = t.table("B·A", &numbered(outputs), &numbered(inputs));
    let mut b_table = t.table("B", &numbered(outputs), &numbered(rank));
    let mut a_table = t.table("A", &numbered(rank), &numbered(inputs));
    let chart = t.plot("loss", &["loss"], "epoch", "half mean squared error");
    t.set("numbers in W", outputs * inputs);
    t.set("numbers trained", rank * (outputs + inputs));
    show(&mut b_table, &model.b);
    show(&mut a_table, &model.a);
    show(&mut update_table, &product(&model.b, &model.a));

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let plot_every = input["plot_every"].as_i64();
    let rate = input["learning_rate"].as_f64();
    for epoch in 1..=epochs {
        if (epoch - 1) % plot_every == 0 {
            chart.add("loss", epoch - 1, model.loss(&xs, &ys));
        }
        model.step(&xs, &ys, rate);
        if epoch % every == 0 || epoch == epochs {
            t.set("epoch", epoch);
            show(&mut b_table, &model.b);
            show(&mut a_table, &model.a);
            show(&mut update_table, &product(&model.b, &model.a));
        }
    }
    let final_loss = model.loss(&xs, &ys);
    chart.add("loss", epochs, final_loss);
    t.set("loss", final_loss);
    let mut gap = 0.0; // the largest difference between the learned update and the wanted change
    let learned = product(&model.b, &model.a);
    for r in 0..outputs {
        for c in 0..inputs {
            if gap < (learned[r][c] - wanted[r][c]).abs() {
                gap = (learned[r][c] - wanted[r][c]).abs();
            }
        }
    }
    t.set("largest gap", gap);
    if gap < 0.05 {
        t.note(format!(
            "B·A matches the wanted change with {} trained numbers; W's {} were never written",
            rank * (outputs + inputs),
            outputs * inputs
        ));
    } else {
        t.note(format!("Rank {rank} cannot reach the wanted change: the loss has stopped falling above zero"));
    }
}
