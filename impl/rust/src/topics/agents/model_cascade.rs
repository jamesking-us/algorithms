//! Model routing by cascade: every request goes to a cheap model first, which answers and says how
//! confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
//! answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
//! depends on whether the cheap model's confidence can be trusted.

use algoviz::prelude::*;

const DIFFICULTY: usize = 0; // the rows of the table of requests
const CONFIDENCE: usize = 1;
const CHEAP_RIGHT: usize = 2;
const COSTLY_RIGHT: usize = 3;
const ESCALATED: usize = 0; // the columns of the sweep
const COST: usize = 1;
const CORRECT: usize = 2;

#[derive(Clone, Copy)]
struct Result {
    escalated: i64,
    cost: i64,
    correct: i64,
}

/// Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent; its
/// confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has nothing
/// to do with the difficulty if it is overconfident. The costly one is right costly_accuracy percent of the
/// time whatever the difficulty.
fn stand_in_models(
    difficulties: &[i64],
    overconfident: bool,
    costly_accuracy: i64,
    prng: &mut Prng,
    requests: &mut TracedGrid,
) {
    for (r, &difficulty) in difficulties.iter().enumerate() {
        let cheap_right = prng.next_int(100i64) >= difficulty;
        let noise = prng.next_int(21i64);
        let confidence = (if overconfident { 75 + noise } else { 100 - difficulty + noise - 10 }).clamp(0, 99);
        let costly_right = prng.next_int(100i64) < costly_accuracy;
        requests.set(DIFFICULTY, r, difficulty);
        requests.set(CONFIDENCE, r, confidence);
        requests.set(CHEAP_RIGHT, r, if cheap_right { 1 } else { 0 });
        requests.set(COSTLY_RIGHT, r, if costly_right { 1 } else { 0 });
    }
}

/// Route every request at one threshold. Return how many escalated, the total cost and the number of
/// correct answers.
fn cascade(requests: &TracedGrid, threshold: i64, cheap_cost: i64, costly_cost: i64) -> Result {
    let mut escalated = 0;
    let mut cost = 0;
    let mut correct = 0;
    for r in 0..requests.cols() {
        cost += cheap_cost; // the cheap model always runs
        if requests.value(CONFIDENCE, r) < threshold {
            escalated += 1;
            cost += costly_cost;
            correct += requests.value(COSTLY_RIGHT, r);
            requests.mark(CONFIDENCE, r, "frontier");
        } else {
            correct += requests.value(CHEAP_RIGHT, r);
        }
    }
    Result { escalated, cost, correct }
}

/// Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy.
fn sweep(
    requests: &TracedGrid,
    thresholds: &[i64],
    costs: (i64, i64),
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
) -> Vec<Result> {
    let (cheap_cost, costly_cost) = costs;
    let mut results = Vec::new();
    let n = requests.cols();
    for &threshold in thresholds {
        t.set("threshold", threshold);
        let result = cascade(requests, threshold, cheap_cost, costly_cost);
        let row = table.add_labelled_row(&format!("below {threshold}"));
        table.set(row, ESCALATED, result.escalated);
        table.set(row, COST, result.cost);
        table.set(row, CORRECT, result.correct);
        chart.add("cascade", result.cost, result.correct as f64 / n as f64);
        results.push(result);
    }
    results
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Escalated");
    t.legend("done", "Chosen threshold");
    let difficulties = input["difficulties"].as_i64_vec();
    let thresholds = input["thresholds"].as_i64_vec();
    let n = difficulties.len();
    let columns: Vec<String> = (0..n).map(|r| (r + 1).to_string()).collect();
    let mut requests = t.table("requests", &["difficulty", "confidence", "cheap right", "costly right"], &columns);
    let mut prng = Prng::new(input["seed"].as_u64());
    stand_in_models(
        &difficulties,
        input["overconfident"].as_bool(),
        input["costly_accuracy"].as_i64(),
        &mut prng,
        &mut requests,
    );
    let mut table = t.table("sweep", NO_LABELS, &["escalated", "cost", "correct"]);
    let chart = t.plot("cost against accuracy", &["cascade", "straight line"], "total cost (cents)", "share correct");
    let results = sweep(
        &requests,
        &thresholds,
        (input["cheap_cost"].as_i64(), input["costly_cost"].as_i64()),
        &mut table,
        &chart,
        t,
    );
    // The straight line between the two ends is what escalating requests at random would give.
    let first = results[0];
    let last = results[results.len() - 1];
    chart.add("straight line", first.cost, first.correct as f64 / n as f64);
    chart.add("straight line", last.cost, last.correct as f64 / n as f64);
    let mut best = 0; // the cheapest threshold whose accuracy is within one answer of the best
    let mut most = 0;
    for result in &results {
        if result.correct > most {
            most = result.correct;
        }
    }
    while results[best].correct < most - 1 {
        best += 1;
    }
    table.mark(best, CORRECT, "done");
    let everything = format!("Escalating everything costs {} cents for {} of {n} correct. ", last.cost, last.correct);
    if best == results.len() - 1 {
        t.note(format!(
            "{everything}No lower threshold comes within one answer of that: this confidence does not pick out the \
             requests that need the costly model"
        ));
    } else {
        let chosen = &results[best];
        t.note(format!(
            "{everything}Escalating only below {} costs {} cents for {} correct",
            thresholds[best], chosen.cost, chosen.correct
        ));
    }
}
