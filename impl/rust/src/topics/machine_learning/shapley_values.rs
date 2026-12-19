//! Shapley values: sharing out one prediction among the features that produced it.
//!
//! The features are added to a baseline one at a time, in some order, and each is credited with the amount the
//! model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
//! (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
//! the model is given its baseline value instead of its real one.

use algoviz::prelude::*;

type Vector = Vec<f64>;

const SAME: f64 = 1e-9; // two contributions closer than this are treated as equal

/// A sum of products: output = bias + Σ weight·(the product of the inputs the term names).
struct Model {
    bias: f64,
    weights: Vector,
    members: Vec<Vec<usize>>,
}

impl Model {
    fn new(spec: &Json) -> Model {
        let mut weights = Vec::new();
        let mut members = Vec::new();
        for term in spec["terms"].as_array() {
            weights.push(term["weight"].as_f64());
            members.push(term["of"].as_array().iter().map(|i| i.as_usize()).collect());
        }
        Model { bias: spec["bias"].as_f64(), weights, members }
    }

    fn output(&self, x: &[f64]) -> f64 {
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
}

fn holds(coalition: usize, feature: usize) -> bool {
    (coalition >> feature) & 1 == 1
}

/// The model's output with the coalition's features at their real values and the rest at the baseline.
///
/// A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
fn coalition_output(model: &Model, point: &[f64], baseline: &[f64], coalition: usize) -> f64 {
    let mixed: Vector = (0..point.len()).map(|i| if holds(coalition, i) { point[i] } else { baseline[i] }).collect();
    model.output(&mixed)
}

fn coalition_name(names: &[String], coalition: usize) -> String {
    let members: Vec<&str> =
        names.iter().enumerate().filter(|&(i, _)| holds(coalition, i)).map(|(_, name)| name.as_str()).collect();
    if members.is_empty() { "none".to_string() } else { members.join("+") }
}

fn ordering_name(names: &[String], order: &[usize]) -> String {
    let members: Vec<&str> = order.iter().map(|&i| names[i].as_str()).collect();
    members.join(", ")
}

fn first_ordering(count: usize) -> Vec<usize> {
    (0..count).collect()
}

/// Rearranges `order` into the next ordering in dictionary order; false if it was the last one.
fn next_ordering(order: &mut [usize]) -> bool {
    let mut i = order.len() as i64 - 2;
    while i >= 0 && order[i as usize] > order[i as usize + 1] {
        i -= 1;
    }
    if i < 0 {
        return false;
    }
    let i = i as usize;
    let mut j = order.len() - 1;
    while order[j] < order[i] {
        j -= 1;
    }
    order.swap(i, j);
    let mut lo = i + 1;
    let mut hi = order.len() - 1;
    while lo < hi {
        order.swap(lo, hi);
        lo += 1;
        hi -= 1;
    }
    true
}

/// What each feature adds when the features join in this order, indexed by feature.
fn contributions(outputs: &[f64], order: &[usize]) -> Vector {
    let mut gains = vec![0.0; order.len()];
    let mut coalition = 0;
    for &feature in order {
        let joined = coalition | (1 << feature);
        gains[feature] = outputs[joined] - outputs[coalition];
        coalition = joined;
    }
    gains
}

/// The Shapley values: each feature's contribution averaged over every ordering.
fn exact_values(outputs: &[f64], count: usize) -> Vector {
    let mut totals = vec![0.0; count];
    let mut order = first_ordering(count);
    let mut orderings = 0;
    loop {
        let gains = contributions(outputs, &order);
        for i in 0..totals.len() {
            totals[i] += gains[i];
        }
        orderings += 1;
        if !next_ordering(&mut order) {
            break;
        }
    }
    for total in totals.iter_mut() {
        *total /= orderings as f64;
    }
    totals
}

/// Whether a and b always add the same amount to any coalition that holds neither of them.
fn interchangeable(outputs: &[f64], count: usize, a: usize, b: usize) -> bool {
    for coalition in 0..(1usize << count) {
        if holds(coalition, a) || holds(coalition, b) {
            continue;
        }
        let with_a = outputs[coalition | (1 << a)];
        let with_b = outputs[coalition | (1 << b)];
        if (with_a - with_b).abs() > SAME {
            return false;
        }
    }
    true
}

/// The traced part: orderings are walked one at a time and the running averages kept.
struct Walk<'a> {
    t: &'a Tracer,
    names: &'a [String],
    outputs: &'a [f64],
    coalitions: &'a TracedGrid,
    orderings: TracedGrid,
    chart: TracedPlot,
    totals: Vector,
    seen: i64,
    order_matters: bool,
    first: Vector,
}

impl<'a> Walk<'a> {
    fn new(t: &'a Tracer, names: &'a [String], outputs: &'a [f64], coalitions: &'a TracedGrid) -> Walk<'a> {
        let orderings = t.table("orderings", NO_LABELS, names);
        let chart = t.plot("running average", names, "orderings so far", "average contribution");
        Walk {
            t,
            names,
            outputs,
            coalitions,
            orderings,
            chart,
            totals: vec![0.0; names.len()],
            seen: 0,
            order_matters: false,
            first: Vec::new(),
        }
    }

    /// Adds the features in this order, crediting each with the change in output as it joins.
    fn take(&mut self, order: &[usize]) {
        let row = self.orderings.add_labelled_row(&ordering_name(self.names, order));
        let gains = contributions(self.outputs, order);
        let mut coalition = 0usize;
        for &feature in order {
            coalition |= 1 << feature;
            self.coalitions.mark(coalition, 0, "active");
            self.orderings.set_real(row, feature, gains[feature]);
        }
        coalition = 0;
        for &feature in order {
            coalition |= 1 << feature;
            self.coalitions.mark(coalition, 0, "idle");
        }
        if self.seen == 0 {
            self.first = gains.clone();
        }
        self.seen += 1;
        for i in 0..self.names.len() {
            if (gains[i] - self.first[i]).abs() > SAME {
                self.order_matters = true;
            }
            self.totals[i] += gains[i];
            self.chart.add(&self.names[i], self.seen, self.totals[i] / self.seen as f64);
        }
        self.t.set("orderings", self.seen);
    }

    fn averages(&self) -> Vector {
        self.totals.iter().map(|&total| total / self.seen as f64).collect()
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["features"].as_string_vec();
    let count = names.len();
    let point = input["point"].as_f64_vec();
    let baseline = input["baseline"].as_f64_vec();
    let model = Model::new(&input["model"]);
    let samples = input["samples"].as_i64();
    t.legend("active", "Coalitions this ordering passes through");
    t.legend("done", "Interchangeable features");
    t.legend("target", "Furthest from the exact value");

    let columns: &[&str] = if samples > 0 {
        &["value here", "baseline", "estimate", "exact"]
    } else {
        &["value here", "baseline", "Shapley value"]
    };
    let mut features = t.table("features", &names, columns);
    for i in 0..count {
        features.set_real(i, 0, point[i]);
        features.set_real(i, 1, baseline[i]);
    }

    // The model is run once for every coalition: members at their real values, the rest at the baseline.
    let coalition_names: Vec<String> =
        (0..(1usize << count)).map(|coalition| coalition_name(&names, coalition)).collect();
    let mut coalitions = t.table("coalitions", &coalition_names, &["model output"]);
    let mut outputs = Vec::new();
    for coalition in 0..(1usize << count) {
        outputs.push(coalition_output(&model, &point, &baseline, coalition));
        coalitions.set_real(coalition, 0, outputs[coalition]);
    }
    let last = outputs[outputs.len() - 1];
    let gap = last - outputs[0];
    t.set("baseline output", outputs[0]);
    t.set("prediction", last);
    t.set("prediction - baseline output", gap);
    t.note(
        "Each ordering adds the features to the baseline one at a time; a feature is credited with the change in \
         output when it joins",
    );

    let mut walk = Walk::new(t, &names, &outputs, &coalitions);
    if samples > 0 {
        let mut prng = Prng::new(input["seed"].as_u64());
        for _ in 0..samples {
            let mut order = first_ordering(count);
            prng.shuffle(&mut order);
            walk.take(&order);
        }
    } else {
        let mut order = first_ordering(count);
        loop {
            walk.take(&order);
            if !next_ordering(&mut order) {
                break;
            }
        }
    }

    let values = walk.averages();
    let mut total = 0.0;
    for (i, &value) in values.iter().enumerate() {
        features.set_real(i, 2, value);
        total += value;
    }
    t.set("sum of values", total);

    if samples > 0 {
        let exact = exact_values(&outputs, count);
        let mut worst = 0;
        for (i, &value) in exact.iter().enumerate() {
            features.set_real(i, 3, value);
            if (values[i] - value).abs() > (values[worst] - exact[worst]).abs() {
                worst = i;
            }
        }
        let error = (values[worst] - exact[worst]).abs();
        t.set("largest error", error);
        if error > SAME {
            features.mark(worst, 2, "target");
            t.note(format!(
                "{samples} sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for {}",
                names[worst]
            ));
        } else {
            t.note(format!("{samples} sampled orderings happen to give the exact values here"));
        }
        return;
    }

    let mut twins = false;
    for a in 0..count {
        for b in a + 1..count {
            if interchangeable(&outputs, count, a, b) && values[a].abs() > SAME {
                features.mark(a, 2, "done");
                features.mark(b, 2, "done");
                twins = true;
                t.note(format!(
                    "{} and {} add the same amount to every coalition that has neither, so they get equal credit",
                    names[a], names[b]
                ));
            }
        }
    }
    if !walk.order_matters {
        t.note(
            "Every ordering gives each feature the same contribution: with no interactions in the model, order does \
             not matter",
        );
    } else if !twins {
        t.note(format!(
            "What a feature adds depends on who joined before it; its Shapley value is the average over all {} orderings",
            walk.seen
        ));
    }
    if (total - gap).abs() <= SAME {
        t.note(
            "The values add up to the prediction minus the baseline output: nothing is left over and nothing is \
             counted twice",
        );
    }
}
