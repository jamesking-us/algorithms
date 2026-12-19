//! Successive halving: give every configuration a small training budget, keep the best scoring part,
//! multiply the budget and repeat, so that most of the budget goes to the configurations that look best.

use algoviz::prelude::*;

/// The score a configuration would reach after some epochs of training, without measurement noise:
/// it rises towards `final_score`, quickly at first, at a rate set by `speed`.
fn learning_curve(final_score: f64, speed: f64, epochs: i64) -> f64 {
    final_score * (1.0 - fmath::exp(-speed * epochs as f64))
}

/// A score as a whole number, for a bar; never below zero.
fn rounded(score: f64) -> i64 {
    if score > 0.0 { (score + 0.5) as i64 } else { 0 }
}

/// The configurations in order of score, best first; equal scores keep their order. An insertion sort.
fn ranked(alive: &[usize], score: &[f64]) -> Vec<usize> {
    let mut order = alive.to_vec();
    for i in 1..order.len() {
        let moving = order[i];
        let mut j = i;
        while j > 0 && score[order[j - 1]] < score[moving] {
            order[j] = order[j - 1];
            j -= 1;
        }
        order[j] = moving;
    }
    order
}

struct Outcome {
    winner: usize,
    spent: i64,        // epochs of training in all
    trained: Vec<i64>, // the epochs each configuration was given
}

/// How the search is run.
struct Search {
    noise: f64,
    keep_percent: i64,
    min_budget: i64,
    growth: i64,
    max_budget: i64,
}

/// Run the rungs until one configuration is left.
///
/// Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not had
/// yet. At the full budget the best one left wins outright.
fn successive_halving(finals: &[f64], speeds: &[f64], search: &Search, prng: &mut Prng, t: &Tracer) -> Outcome {
    let Search { noise, keep_percent, min_budget, growth, max_budget } = *search;
    let count = finals.len();
    let mut bars = t.array("score", vec![0; count]);
    let chart = t.plot("budget", &["successive halving", "train all fully"], "rung", "epochs spent");
    let mut score = vec![0.0; count];
    let mut trained = vec![0i64; count]; // the epochs each configuration has had
    let mut alive: Vec<usize> = (0..count).collect();
    let mut budget = if min_budget < max_budget { min_budget } else { max_budget };
    let mut spent = 0;
    let mut rung = 0;
    loop {
        rung += 1;
        if alive.len() == 1 {
            budget = max_budget; // the last one left is trained to the end
        }
        t.set("rung", rung);
        t.set("epochs each", budget);
        for &config in &alive {
            spent += budget - trained[config];
            trained[config] = budget;
            score[config] = learning_curve(finals[config], speeds[config], budget) + noise * prng.next_gaussian();
            bars.set(config, rounded(score[config]));
        }
        t.set("epochs spent", spent);
        chart.add("successive halving", rung, spent);
        chart.add("train all fully", rung, count as i64 * max_budget);
        if alive.len() == 1 {
            break;
        }
        let mut keep = alive.len() as i64 * keep_percent / 100;
        if keep < 1 || budget == max_budget {
            keep = 1;
        }
        t.note(format!(
            "Rung {rung} is scored. Trained: {}, kept: {keep}, eliminated: {}",
            alive.len(),
            alive.len() as i64 - keep
        ));
        let order = ranked(&alive, &score);
        let mut kept = vec![false; count];
        for &config in &order[..keep as usize] {
            kept[config] = true;
        }
        let mut left = Vec::new();
        for &config in &alive {
            if kept[config] {
                left.push(config);
            } else {
                bars.mark(config, "rejected");
            }
        }
        alive = left;
        if alive.len() == 1 && budget == max_budget {
            break;
        }
        budget = if budget * growth < max_budget { budget * growth } else { max_budget };
    }
    bars.mark(alive[0], "done");
    Outcome { winner: alive[0], spent, trained }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Eliminated");
    t.legend("done", "Winner");
    t.legend("target", "Best at the full budget");
    let mut finals = Vec::new();
    let mut speeds = Vec::new();
    for config in input["configurations"].as_array() {
        finals.push(config[0].as_f64());
        speeds.push(config[1].as_f64());
    }
    let count = finals.len();
    let max_budget = input["max_budget"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let search = Search {
        noise: input["noise"].as_f64(),
        keep_percent: input["keep_percent"].as_i64(),
        min_budget: input["min_budget"].as_i64(),
        growth: input["growth"].as_i64(),
        max_budget,
    };
    let outcome = successive_halving(&finals, &speeds, &search, &mut prng, t);
    let winner = outcome.winner;

    // What nobody running the search gets to see: every configuration trained to the end, without noise.
    let mut truth = Vec::new();
    let mut shown = Vec::new();
    for config in 0..count {
        truth.push(learning_curve(finals[config], speeds[config], max_budget));
        shown.push(rounded(truth[config]));
    }
    let mut best = 0;
    for config in 1..count {
        if truth[config] > truth[best] {
            best = config;
        }
    }
    let reveal = t.array("score at the full budget", shown);
    reveal.mark(best, "target");
    reveal.mark(winner, "done");
    let cost = format!(
        "The search spent {} epochs; training all {count} fully takes {}",
        outcome.spent,
        count as i64 * max_budget
    );
    if winner == best {
        t.note(format!("Configuration {winner} won and is also the best at the full budget. {cost}"));
    } else {
        t.note(format!(
            "Configuration {winner} won with {} at the full budget, but configuration {best} would have reached {}: it was eliminated after {} of {max_budget} epochs. {cost}",
            rounded(truth[winner]),
            rounded(truth[best]),
            outcome.trained[best]
        ));
    }
}
