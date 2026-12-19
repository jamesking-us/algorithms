//! PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
//! batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
//! ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
//! starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
//! the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
//! of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
//! the band in the direction its advantage favours, that pull stops pushing.
//!
//! The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
//! the ratios and the updates are the real computation.

use algoviz::prelude::*;

// The batch table's columns.
const MEAN: usize = 0;
const TAKEN: usize = 1;
const ADVANTAGE: usize = 2;
const OLD: usize = 3;
const NEW: usize = 4;
const RATIO: usize = 5;

/// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
fn softmax(preferences: &[f64]) -> Vec<f64> {
    let mut top = preferences[0];
    for &value in preferences {
        if value > top {
            top = value;
        }
    }
    let mut weights: Vec<f64> = preferences.iter().map(|&value| fmath::exp(value - top)).collect();
    let mut total = 0.0;
    for &weight in &weights {
        total += weight;
    }
    for weight in weights.iter_mut() {
        *weight /= total;
    }
    weights
}

/// The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
fn sample(probabilities: &[f64], u: f64) -> usize {
    let mut edge = 0.0;
    let last = probabilities.len() - 1;
    for (arm, &probability) in probabilities.iter().enumerate().take(last) {
        edge += probability;
        if u < edge {
            return arm;
        }
    }
    last
}

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5) as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

/// The average reward the policy would earn: known here because the bandit is scripted.
fn expected_return(policy: &[f64], means: &[f64]) -> f64 {
    let mut total = 0.0;
    for arm in 0..policy.len() {
        total += policy[arm] * means[arm];
    }
    total
}

/// One batch of pulls: the arms and their advantages.
struct Batch {
    arms: Vec<usize>,
    advantages: Vec<f64>,
}

/// One training run. No epsilon means the plain, unclipped surrogate objective.
struct Learner {
    means: Vec<f64>,
    noise: f64,
    epsilon: Option<f64>,
    rate: f64,
    prng: Prng,
    preference: Vec<f64>,
}

impl Learner {
    fn new(means: &[f64], noise: f64, epsilon: Option<f64>, rate: f64, seed: u64) -> Learner {
        Learner {
            means: means.to_vec(),
            noise,
            epsilon,
            rate,
            prng: Prng::new(seed),
            preference: vec![0.0; means.len()],
        }
    }

    /// Pull `size` arms from the current policy.
    fn collect(&mut self, size: i64) -> Batch {
        let policy = softmax(&self.preference);
        let mut batch = Batch { arms: Vec::new(), advantages: Vec::new() };
        let mut rewards = Vec::new();
        for _ in 0..size {
            let arm = sample(&policy, self.prng.next_double());
            batch.arms.push(arm);
            let gaussian = self.prng.next_gaussian();
            rewards.push(self.means[arm] + self.noise * gaussian);
        }
        let mut average = 0.0;
        for &reward in &rewards {
            average += reward;
        }
        average /= size as f64;
        for &reward in &rewards {
            batch.advantages.push(reward - average);
        }
        batch
    }

    /// One step of gradient ascent on the surrogate objective over the whole batch.
    fn epoch(&mut self, batch: &Batch, old: &[f64]) {
        let policy = softmax(&self.preference);
        let mut gradient = vec![0.0; policy.len()];
        for i in 0..batch.arms.len() {
            let arm = batch.arms[i];
            let advantage = batch.advantages[i];
            let ratio = policy[arm] / old[arm];
            if let Some(epsilon) = self.epsilon {
                if advantage > 0.0 && ratio > 1.0 + epsilon {
                    continue; // clipped: this pull has pushed its arm up enough
                }
                if advantage < 0.0 && ratio < 1.0 - epsilon {
                    continue; // clipped: it has pushed its arm down enough
                }
            }
            // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
            for k in 0..policy.len() {
                gradient[k] += advantage * ratio * ((if k == arm { 1.0 } else { 0.0 }) - policy[k]);
            }
        }
        for k in 0..policy.len() {
            self.preference[k] += self.rate * gradient[k] / batch.arms.len() as f64;
        }
    }
}

/// The arm the policy pulls most often; the first of them if several tie.
fn most_likely(policy: &[f64]) -> usize {
    let mut top = 0;
    for arm in 0..policy.len() {
        if policy[arm] > policy[top] {
            top = arm;
        }
    }
    top
}

fn epsilon_of(run: &Json) -> Option<f64> {
    if run["epsilon"].is_null() {
        return None;
    }
    Some(run["epsilon"].as_f64())
}

/// A whole training run, untraced. Returns the final policy.
#[allow(clippy::too_many_arguments)]
fn train(
    means: &[f64],
    noise: f64,
    epsilon: Option<f64>,
    rate: f64,
    seed: u64,
    iterations: i64,
    batch_size: i64,
    epochs: i64,
) -> Vec<f64> {
    let mut learner = Learner::new(means, noise, epsilon, rate, seed);
    for _ in 0..iterations {
        let old = softmax(&learner.preference);
        let batch = learner.collect(batch_size);
        for _ in 0..epochs {
            learner.epoch(&batch, &old);
        }
    }
    softmax(&learner.preference)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Outside the clip band");
    let mut names = Vec::new();
    let mut means = Vec::new();
    for a in input["arms"].as_array() {
        names.push(a["name"].as_str().to_string());
        means.push(a["mean"].as_f64());
    }
    let runs = input["runs"].as_array();
    let run_names: Vec<String> = runs.iter().map(|r| r["name"].as_str().to_string()).collect();
    let iterations = input["iterations"].as_i64();
    let batch_size = input["batch"].as_i64();
    let epochs = input["epochs"].as_i64();
    let noise = input["noise"].as_f64();
    let rate = input["rate"].as_f64();
    let seed = input["seed"].as_u64();
    let arms = means.len();
    let mut best = 0;
    for arm in 0..arms {
        if means[arm] > means[best] {
            best = arm;
        }
    }
    let returns = t.plot("return", &run_names, "iteration", "expected reward");
    returns.reference("best arm", means[best]);
    let epsilon = epsilon_of(&runs[0]); // the first run is shown in detail
    let ratios = t.plot_with(
        "ratio",
        &names,
        "iteration",
        "new / old probability",
        &PlotOptions { log_y: true, ..Default::default() },
    );
    if let Some(epsilon) = epsilon {
        ratios.reference("1 + epsilon", 1.0 + epsilon);
        if epsilon < 1.0 {
            ratios.reference("1 - epsilon", 1.0 - epsilon); // a ratio cannot fall below 0
        }
    }
    let mut table = t.table("batch", &names, &["mean", "pulls", "advantage", "old", "new", "ratio"]);
    for arm in 0..arms {
        table.set_real(arm, MEAN, means[arm]);
    }
    let mut learners: Vec<Learner> =
        runs.iter().map(|r| Learner::new(&means, noise, epsilon_of(r), rate, seed)).collect();
    for r in 0..runs.len() {
        returns.add(&run_names[r], 0, expected_return(&softmax(&learners[r].preference), &means));
    }
    for iteration in 1..=iterations {
        t.set("iteration", iteration);
        for r in 0..runs.len() {
            let learner = &mut learners[r];
            let old = softmax(&learner.preference);
            let batch = learner.collect(batch_size);
            for _ in 0..epochs {
                learner.epoch(&batch, &old);
            }
            let policy = softmax(&learner.preference);
            if r == 0 {
                for arm in 0..arms {
                    let mut pulls = 0;
                    let mut total = 0.0;
                    for i in 0..batch.arms.len() {
                        if batch.arms[i] == arm {
                            pulls += 1;
                            total += batch.advantages[i];
                        }
                    }
                    let ratio = policy[arm] / old[arm];
                    table.set(arm, TAKEN, pulls);
                    if pulls > 0 {
                        table.set_real(arm, ADVANTAGE, total / pulls as f64);
                    } else {
                        table.set_text(arm, ADVANTAGE, "-");
                    }
                    table.set_real(arm, OLD, old[arm]);
                    table.set_real(arm, NEW, policy[arm]);
                    table.set_real(arm, RATIO, ratio);
                    let outside = epsilon.is_some_and(|epsilon| ratio > 1.0 + epsilon || ratio < 1.0 - epsilon);
                    table.mark(arm, RATIO, if outside { "rejected" } else { "idle" });
                    ratios.add(&names[arm], iteration, ratio);
                }
            }
            returns.add(&run_names[r], iteration, expected_return(&policy, &means));
        }
    }
    for r in 0..runs.len() {
        let policy = softmax(&learners[r].preference);
        let top = most_likely(&policy);
        t.note(format!(
            "{}: expected reward {} of a possible {}; the policy pulls {} {}% of the time",
            run_names[r],
            decimal(expected_return(&policy, &means)),
            decimal(means[best]),
            names[top],
            (policy[top] * 100.0 + 0.5) as i64
        ));
    }
    let trials = input["trials"].as_i64();
    let mut summary = String::new();
    for r in 0..runs.len() {
        let mut locked = 0;
        let mut earned = 0.0;
        for trial in 1..=trials {
            let policy = train(&means, noise, epsilon_of(&runs[r]), rate, trial as u64, iterations, batch_size, epochs);
            let top = most_likely(&policy);
            if top != best && policy[top] >= 0.9 {
                locked += 1;
            }
            earned += expected_return(&policy, &means);
        }
        if r > 0 {
            summary += "; ";
        }
        summary += &format!(
            "{} ends locked onto a worse arm in {} and earns {} on average",
            run_names[r],
            locked,
            decimal(earned / trials as f64)
        );
    }
    t.note(format!("Trained again with seeds 1 to {trials}: {summary}"));
}
