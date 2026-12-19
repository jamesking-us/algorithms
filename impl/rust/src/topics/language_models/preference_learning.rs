//! Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
//! model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
//! answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
//! reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
//! pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//!
//! The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
//! (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
//! generator. The fitting and the DPO updates are the real computations, on five answers.

use algoviz::prelude::*;

const QUALITY: usize = 0; // then one policy column per beta
const LENGTH: usize = 1;
const REWARD: usize = 2;
const REFERENCE: usize = 3;

type Pair = (usize, usize); // (preferred answer, other answer)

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

/// Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow.
fn softmax(logits: &[f64]) -> Vec<f64> {
    let mut top = logits[0];
    for &value in logits {
        if value > top {
            top = value;
        }
    }
    let mut weights: Vec<f64> = logits.iter().map(|&value| fmath::exp(value - top)).collect();
    let mut total = 0.0;
    for &weight in &weights {
        total += weight;
    }
    for weight in &mut weights {
        *weight /= total;
    }
    weights
}

/// The answers from the highest score to the lowest; equal scores keep their order.
fn order_by(scores: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..scores.len() {
        let mut k = order.len();
        while k > 0 && scores[order[k - 1]] < scores[i] {
            k -= 1;
        }
        order.insert(k, i);
    }
    order
}

/// The scripted labeller: pick two different answers and return (preferred, other).
fn label(prng: &mut Prng, quality: &[f64], length: &[i64], noise: f64, length_bias: f64) -> Pair {
    let n = quality.len();
    let i = prng.next_int(n);
    let mut j = prng.next_int(n - 1);
    if j >= i {
        j += 1;
    }
    let mut gap = (quality[i] + length_bias * length[i] as f64) - (quality[j] + length_bias * length[j] as f64);
    let g = prng.next_gaussian();
    gap += noise * g;
    if gap > 0.0 { (i, j) } else { (j, i) }
}

/// Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model.
fn fit_rewards(
    pairs: &[Pair],
    n: usize,
    epochs: i64,
    rate: f64,
    chart: &TracedPlot,
    names: &[String],
    every: i64,
) -> Vec<f64> {
    let mut reward = vec![0.0; n];
    for epoch in 1..=epochs {
        let mut gradient = vec![0.0; n];
        for &(winner, loser) in pairs {
            // How surprised the model still is.
            let push = 1.0 - fmath::sigmoid(reward[winner] - reward[loser]);
            gradient[winner] += push;
            gradient[loser] -= push;
        }
        for k in 0..reward.len() {
            reward[k] += rate * gradient[k] / pairs.len() as f64;
        }
        if epoch % every == 0 || epoch == 1 {
            for k in 0..n {
                chart.add(&names[k], epoch, reward[k]);
            }
        }
    }
    reward
}

/// DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
/// beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
/// The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs.
fn train_dpo(
    pairs: &[Pair],
    reference: &[f64],
    beta: f64,
    epochs: i64,
    rate: f64,
    table: &mut TracedGrid,
    column: usize,
) -> Vec<f64> {
    let n = reference.len();
    let mut logits = reference.to_vec();
    let mut shown = 1; // the next epoch after which the table is brought up to date
    for epoch in 1..=epochs {
        let mut gradient = vec![0.0; n];
        for &(w, l) in pairs {
            let margin = beta * ((logits[w] - logits[l]) - (reference[w] - reference[l]));
            let push = beta * (1.0 - fmath::sigmoid(margin));
            gradient[w] += push;
            gradient[l] -= push;
        }
        for k in 0..n {
            logits[k] += rate * gradient[k] / pairs.len() as f64;
        }
        if epoch == shown || epoch == epochs {
            let policy = softmax(&logits);
            for (k, &p) in policy.iter().enumerate() {
                table.set_real(k, column, p);
            }
            shown *= 2;
        }
    }
    softmax(&logits)
}

/// A probability as a whole number of percent, rounded to the nearest.
fn percent(p: f64) -> i64 {
    (p * 100.0 + 0.5) as i64
}

fn ranking(order: &[usize], names: &[String]) -> String {
    let mut text = String::new();
    for (i, &k) in order.iter().enumerate() {
        if i > 0 {
            text += " > ";
        }
        text += &names[k];
    }
    text
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Ranked as truly");
    t.legend("rejected", "Ranked out of place");
    let answers = &input["answers"];
    let n = answers.len();
    let mut names = Vec::new();
    let mut rows = Vec::new();
    let mut quality = Vec::new();
    let mut length = Vec::new();
    for a in answers.as_array() {
        names.push(a["name"].as_str().to_string());
        rows.push(format!("{}: {}", a["name"].as_str(), a["text"].as_str()));
        quality.push(a["quality"].as_f64());
        length.push(a["length"].as_i64());
    }
    let betas = input["betas"].as_f64_vec();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut wins = t.table("wins", &names, &names);
    let mut columns: Vec<String> = ["quality", "length", "reward", "reference"].map(String::from).to_vec();
    for &b in &betas {
        columns.push(format!("policy beta={}", decimal(b)));
    }
    let mut table = t.table("answers", &rows, &columns);
    let reference = input["reference"].as_f64_vec();
    let start = softmax(&reference);
    for k in 0..n {
        table.set_real(k, QUALITY, quality[k]);
        table.set(k, LENGTH, length[k]);
        table.set_real(k, REFERENCE, start[k]);
    }
    let mut counts = vec![vec![0; n]; n];
    let mut pairs = Vec::new();
    let comparisons = input["comparisons"].as_i64();
    for _ in 0..comparisons {
        let (winner, loser) =
            label(&mut prng, &quality, &length, input["noise"].as_f64(), input["length_bias"].as_f64());
        pairs.push((winner, loser));
        counts[winner][loser] += 1;
        let count = counts[winner][loser];
        wins.set(winner, loser, count);
    }
    let chart = t.plot("reward model", &names, "epoch", "reward");
    let every = input["show_every"].as_i64();
    let reward = fit_rewards(&pairs, n, input["epochs"].as_i64(), input["rate"].as_f64(), &chart, &names, every);
    let learned = order_by(&reward);
    let truth = order_by(&quality);
    for place in 0..n {
        let k = learned[place];
        table.set_real(k, REWARD, reward[k]);
        table.mark(k, REWARD, if k == truth[place] { "done" } else { "rejected" });
    }
    let verdict = if learned == truth { "the same order" } else { "a different order" };
    t.note(format!(
        "Rewards rank the answers {}; their hidden quality ranks them {}: {verdict}",
        ranking(&learned, &names),
        ranking(&truth, &names)
    ));
    for (b, &beta) in betas.iter().enumerate() {
        let policy = train_dpo(
            &pairs,
            &reference,
            beta,
            input["dpo_epochs"].as_i64(),
            input["dpo_rate"].as_f64(),
            &mut table,
            REFERENCE + 1 + b,
        );
        // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
        let shifted: Vec<f64> = (0..n).map(|k| reference[k] + reward[k] / beta).collect();
        let target = softmax(&shifted);
        let top = order_by(&policy)[0];
        t.note(format!(
            "DPO with beta = {}: the policy gives {} {}% (the reference gave {}%). Reweighting the reference by \
             exp(reward / beta) predicts {}%",
            decimal(beta),
            names[top],
            percent(policy[top]),
            percent(start[top]),
            percent(target[top])
        ));
    }
}
