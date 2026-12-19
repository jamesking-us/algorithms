//! Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//!
//! The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
//! Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
//! b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
//! weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

/// Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1.
fn make_examples(prng: &mut Prng, count: i64, features: usize, sparsity: f64) -> Matrix {
    let mut examples = Vec::new();
    for _ in 0..count {
        let mut x = Vec::new();
        for _ in 0..features {
            let value = prng.next_double();
            let keep = prng.next_double();
            x.push(if keep >= sparsity { value } else { 0.0 });
        }
        examples.push(x);
    }
    examples
}

/// W has one row per hidden dimension and one column per feature; b has one bias per feature.
struct ToyModel {
    w: Matrix,
    b: Vector,
    w_velocity: Matrix,
    b_velocity: Vector,
}

impl ToyModel {
    fn new(features: usize, hidden: usize, prng: &mut Prng, scale: f64) -> ToyModel {
        let mut w = vec![vec![0.0; features]; hidden];
        for row in w.iter_mut() {
            for weight in row.iter_mut() {
                let draw = prng.next_gaussian();
                *weight = draw * scale;
            }
        }
        ToyModel {
            w,
            b: vec![0.0; features],
            w_velocity: vec![vec![0.0; features]; hidden],
            b_velocity: vec![0.0; features],
        }
    }

    /// h = W·x: every feature present adds its own direction, scaled by its value.
    fn squeeze(&self, x: &[f64]) -> Vector {
        let mut h = Vec::new();
        for row in &self.w {
            let mut total = 0.0;
            for i in 0..x.len() {
                total += row[i] * x[i];
            }
            h.push(total);
        }
        h
    }

    /// Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias.
    fn scores(&self, h: &[f64]) -> Vector {
        let mut z = Vec::new();
        for i in 0..self.b.len() {
            let mut total = self.b[i];
            for k in 0..h.len() {
                total += self.w[k][i] * h[k];
            }
            z.push(total);
        }
        z
    }

    /// x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features.
    fn rebuild(&self, x: &[f64]) -> Vector {
        let mut y = self.scores(&self.squeeze(x));
        for value in y.iter_mut() {
            *value = if *value > 0.0 { *value } else { 0.0 };
        }
        y
    }

    /// The squared error of the rebuilt features, each weighted by its importance, averaged over examples.
    fn loss(&self, examples: &Matrix, importance: &[f64]) -> f64 {
        let mut total = 0.0;
        for x in examples {
            let y = self.rebuild(x);
            for i in 0..x.len() {
                total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
            }
        }
        total / examples.len() as f64
    }

    /// One step of gradient descent with momentum on all the examples.
    fn step(&mut self, examples: &Matrix, importance: &[f64], rate: f64, momentum: f64) {
        let features = self.b.len();
        let hidden = self.w.len();
        let mut w_slope = vec![vec![0.0; features]; hidden];
        let mut b_slope = vec![0.0; features];
        for x in examples {
            let h = self.squeeze(x);
            let z = self.scores(&h);
            // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
            let delta: Vector =
                (0..features).map(|i| if z[i] > 0.0 { 2.0 * importance[i] * (z[i] - x[i]) } else { 0.0 }).collect();
            for i in 0..features {
                b_slope[i] += delta[i];
            }
            for k in 0..hidden {
                let mut back = 0.0; // the error as seen from hidden dimension k
                for i in 0..features {
                    back += self.w[k][i] * delta[i];
                }
                for i in 0..features {
                    // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
                    w_slope[k][i] += h[k] * delta[i] + back * x[i];
                }
            }
        }
        let count = examples.len() as f64;
        for k in 0..hidden {
            for i in 0..features {
                self.w_velocity[k][i] = momentum * self.w_velocity[k][i] - rate * w_slope[k][i] / count;
                self.w[k][i] += self.w_velocity[k][i];
            }
        }
        for i in 0..features {
            self.b_velocity[i] = momentum * self.b_velocity[i] - rate * b_slope[i] / count;
            self.b[i] += self.b_velocity[i];
        }
    }

    /// (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i.
    fn overlap(&self, i: usize, j: usize) -> f64 {
        let mut total = 0.0;
        for row in &self.w {
            total += row[i] * row[j];
        }
        total
    }
}

/// Each feature's direction as a point with a line from the origin.
fn draw(model: &ToyModel, names: &[String], plane: &mut TracedPlane, points: &[usize]) {
    for (i, &point) in points.iter().enumerate() {
        let x = model.w[0][i];
        let y = model.w[1][i];
        plane.move_to(point, x, y);
        plane.path(&names[i], &[(0.0, 0.0), (x, y)], false, None);
    }
}

/// Features whose direction is at least half a unit long: the model rebuilds these.
fn count_kept(model: &ToyModel) -> i64 {
    let mut kept = 0;
    for i in 0..model.b.len() {
        if model.overlap(i, i) >= 0.25 {
            kept += 1;
        }
    }
    kept
}

/// x rounded to two decimals, so that the table shows short numbers.
fn two_decimals(x: f64) -> f64 {
    let scaled = x * 100.0;
    let whole = if scaled >= 0.0 { (scaled + 0.5) as i64 } else { -((-scaled + 0.5) as i64) };
    whole as f64 / 100.0
}

/// W transpose W, and the biases in a last column.
fn show_overlap(model: &ToyModel, table: &mut TracedGrid) {
    let features = model.b.len();
    for i in 0..features {
        for j in 0..features {
            table.set_real(i, j, two_decimals(model.overlap(i, j)));
        }
        table.set_real(i, features, two_decimals(model.b[i]));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["names"].as_string_vec();
    let importance = input["importance"].as_f64_vec();
    let features = names.len();
    let sparsity = input["sparsity"].as_f64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let examples = make_examples(&mut prng, input["examples"].as_i64(), features, sparsity);
    let mut model = ToyModel::new(features, 2, &mut prng, input["start"].as_f64());

    let mut plane = t.plane("directions", &input["plane"]);
    let mut points = Vec::new();
    for i in 0..features {
        let point = plane.add_with(model.w[0][i], model.w[1][i], names[i].as_str(), "dot");
        plane.group(point, i);
        plane.path(&names[i], &[(0.0, 0.0), (model.w[0][i], model.w[1][i])], false, None);
        points.push(point);
    }
    let chart = t.plot("loss", &["loss"], "epoch", "weighted squared error");
    t.set("sparsity", sparsity);
    t.set("epoch", 0);
    chart.add("loss", 0, model.loss(&examples, &importance));

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let rate = input["rate"].as_f64();
    let momentum = input["momentum"].as_f64();
    for epoch in 1..=epochs {
        model.step(&examples, &importance, rate, momentum);
        if epoch % every == 0 || epoch == epochs {
            t.set("epoch", epoch);
            draw(&model, &names, &mut plane, &points);
            chart.add("loss", epoch, model.loss(&examples, &importance));
        }
    }

    // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
    let mut columns = names.clone();
    columns.push("bias".to_string());
    let mut table = t.table("overlap", &names, &columns);
    show_overlap(&model, &mut table);
    let kept = count_kept(&model);
    t.set("features kept", kept);
    if kept > 2 {
        t.note(format!(
            "{kept} features share 2 dimensions: they cannot all be at right angles, so some of them overlap"
        ));
    } else {
        t.note(format!("{kept} of {features} features keep a direction; the others are left with almost none"));
    }
}
