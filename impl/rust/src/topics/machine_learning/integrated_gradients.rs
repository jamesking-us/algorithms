//! Integrated gradients: credit each input feature with its share of the change in a model's output.
//!
//! The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
//! model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
//! the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
//! Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).

use algoviz::prelude::*;

type Vector = Vec<f64>;

/// f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid
/// as the link. Small enough that its gradient can be written out by hand.
struct Model {
    bias: f64,
    weights: Vector,
    members: Vec<Vec<usize>>,
    sigmoid: bool,
}

impl Model {
    fn new(spec: &Json) -> Model {
        let mut weights = Vec::new();
        let mut members = Vec::new();
        for term in spec["terms"].as_array() {
            weights.push(term["weight"].as_f64());
            members.push(term["of"].as_array().iter().map(|i| i.as_usize()).collect());
        }
        Model { bias: spec["bias"].as_f64(), weights, members, sigmoid: spec["link"].as_str() == "sigmoid" }
    }

    fn inner(&self, x: &[f64]) -> f64 {
        let mut total = self.bias;
        for k in 0..self.weights.len() {
            let mut product = self.weights[k];
            for &i in &self.members[k] {
                product *= x[i];
            }
            total += product;
        }
        total
    }

    fn output(&self, x: &[f64]) -> f64 {
        let z = self.inner(x);
        if self.sigmoid { fmath::sigmoid(z) } else { z }
    }

    /// ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors.
    fn gradient(&self, x: &[f64]) -> Vector {
        let mut slopes = vec![0.0; x.len()];
        for k in 0..self.weights.len() {
            for &i in &self.members[k] {
                let mut product = self.weights[k];
                for &other in &self.members[k] {
                    if other != i {
                        product *= x[other];
                    }
                }
                slopes[i] += product;
            }
        }
        if self.sigmoid {
            let s = fmath::sigmoid(self.inner(x));
            for slope in slopes.iter_mut() {
                *slope *= s * (1.0 - s);
            }
        }
        slopes
    }
}

/// A non-negative number as text with three decimals, the same in every language.
fn three_places(x: f64) -> String {
    let thousandths = (x * 1000.0 + 0.5) as i64;
    format!("{}.{}{}{}", thousandths / 1000, thousandths / 100 % 10, thousandths / 10 % 10, thousandths % 10)
}

fn factorial(n: i64) -> i64 {
    let mut result = 1;
    for k in 2..=n {
        result *= k;
    }
    result
}

/// Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison.
fn shapley(model: &Model, point: &[f64], baseline: &[f64]) -> Vector {
    let n = point.len();
    let mut outputs = Vec::new();
    for coalition in 0..(1usize << n) {
        let mixed: Vector = (0..n).map(|i| if (coalition >> i) & 1 == 1 { point[i] } else { baseline[i] }).collect();
        outputs.push(model.output(&mixed));
    }
    let mut values = vec![0.0; n];
    for (i, value) in values.iter_mut().enumerate() {
        for coalition in 0..(1usize << n) {
            if (coalition >> i) & 1 == 1 {
                continue;
            }
            let mut size = 0;
            for j in 0..n {
                size += ((coalition >> j) & 1) as i64;
            }
            let share = (factorial(size) * factorial(n as i64 - size - 1)) as f64 / factorial(n as i64) as f64;
            *value += share * (outputs[coalition | (1 << i)] - outputs[coalition]);
        }
    }
    values
}

/// The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
/// (m - 0.5)/m of the way from the baseline to the input.
#[allow(clippy::too_many_arguments)]
fn integrated_gradients(
    model: &Model,
    point: &[f64],
    baseline: &[f64],
    steps: i64,
    names: &[String],
    path: &TracedPlot,
    path_series: &str,
    so_far: &TracedPlot,
) -> Vector {
    let n = point.len();
    let mut sums = vec![0.0; n];
    for k in 1..=steps {
        let alpha = (k as f64 - 0.5) / steps as f64;
        let between: Vector = (0..n).map(|i| baseline[i] + alpha * (point[i] - baseline[i])).collect();
        let slopes = model.gradient(&between);
        path.add(path_series, alpha, model.output(&between));
        for i in 0..n {
            sums[i] += slopes[i];
            so_far.add(&names[i], alpha, (point[i] - baseline[i]) * sums[i] / steps as f64);
        }
    }
    (0..n).map(|i| (point[i] - baseline[i]) * sums[i] / steps as f64).collect()
}

fn magnitude(x: f64) -> f64 {
    if x >= 0.0 { x } else { -x }
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["features"].as_string_vec();
    let n = names.len();
    let model = Model::new(&input["model"]);
    let point = input["point"].as_f64_vec();
    let baselines = input["baselines"].as_array();
    let steps = input["steps"].as_i64();
    t.legend("target", "Gradient near zero, feature still matters");

    let mut columns = vec!["input".to_string(), "gradient".to_string(), "grad x input".to_string()];
    for b in baselines {
        let name = b["name"].as_str();
        columns.push(format!("baseline {name}"));
        columns.push(format!("IG from {name}"));
        columns.push(format!("Shapley from {name}"));
    }
    let mut table = t.table("features", &names, &columns);
    let slopes = model.gradient(&point);
    let mut plain = 0.0;
    for i in 0..n {
        table.set_real(i, 0, point[i]);
        table.set_real(i, 1, slopes[i]);
        table.set_real(i, 2, slopes[i] * point[i]);
        plain += slopes[i] * point[i];
    }
    t.set("sum of grad x input", plain);
    let prediction = model.output(&point);
    t.set("f(input)", prediction);

    let series: Vec<String> = baselines.iter().map(|b| format!("from {}", b["name"].as_str())).collect();
    let path = t.plot("along the path", &series, "alpha", "model output");
    path.reference("f(input)", prediction);
    t.note(format!(
        "Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at {steps} points on the straight path from a baseline"
    ));

    for (c, spec) in baselines.iter().enumerate() {
        let baseline = spec["values"].as_f64_vec();
        let name = spec["name"].as_str();
        let column = 3 + 3 * c;
        for (i, &value) in baseline.iter().enumerate().take(n) {
            table.set_real(i, column, value);
        }
        let start = model.output(&baseline);
        path.reference(&format!("f({name})"), start);
        let so_far = t.plot(&format!("attribution from {name}"), &names, "alpha", "attribution so far");
        let credits =
            integrated_gradients(&model, &point, &baseline, steps, &names, &path, &format!("from {name}"), &so_far);
        let values = shapley(&model, &point, &baseline);
        let mut total = 0.0;
        for i in 0..n {
            table.set_real(i, column + 1, credits[i]);
            table.set_real(i, column + 2, values[i]);
            total += credits[i];
        }
        let gap = prediction - start;
        t.set(format!("f(input) - f({name})"), gap);
        t.set(format!("sum of IG from {name}"), total);
        let error = if total >= gap { total - gap } else { gap - total };
        if error <= 0.01 * magnitude(gap) + 1e-9 {
            t.note(format!("From {name}: the attributions add up to f(input) - f({name}), as completeness promises"));
        } else {
            t.note(format!(
                "From {name}: the attributions miss f(input) - f({name}) by {}: {steps} steps are too few for this path",
                three_places(error)
            ));
        }
        let mut flat = 0;
        for i in 0..n {
            if magnitude(slopes[i] * point[i]) < 0.01 && magnitude(credits[i]) >= 0.05 {
                table.mark(i, 2, "target");
                table.mark(i, column + 1, "target");
                flat += 1;
            }
        }
        let miss = if plain >= gap { plain - gap } else { gap - plain };
        if c == 0 && flat == 0 && miss > 0.01 * magnitude(gap) + 1e-9 {
            t.note(format!(
                "Gradient times input adds up to something else than f(input) - f({name}): it carries no such guarantee"
            ));
        }
        if flat > 0 {
            t.note(format!(
                "The model is saturated at the input: the gradient is almost flat there, so gradient times input gives {flat} of the {n} features almost no credit, though the path shows the output climbing as they move"
            ));
        }
    }
}
