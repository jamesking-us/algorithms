//! Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
//! the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
//! agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
//! pass rates would reach by chance.

use algoviz::prelude::*;

const HUMAN: usize = 0; // the rows of the table of labels
const JUDGE: usize = 1;
const PASS: usize = 0; // rows and columns of the confusion matrix
const FAIL: usize = 1;

type Counts = [[i64; 2]; 2];

struct Agreement {
    observed: f64,
    expected: f64,
    kappa: f64,
}

/// A stand-in for a model judging each item: it gives the human's label, except that it turns a pass into
/// a fail with probability pass_to_fail percent and a fail into a pass with fail_to_pass percent.
fn biased_judge(human: &[i64], pass_to_fail: i64, fail_to_pass: i64, prng: &mut Prng) -> Vec<i64> {
    let mut judge = Vec::new();
    for &label in human {
        let flip = prng.next_int(100i64) < (if label == 1 { pass_to_fail } else { fail_to_pass });
        judge.push(if flip { 1 - label } else { label });
    }
    judge
}

/// Count the items by (human label, judge label). Rows are the human's label, columns the judge's.
fn confusion(labels: &TracedGrid, matrix: &mut TracedGrid) -> Counts {
    let mut counts: Counts = [[0, 0], [0, 0]];
    for item in 0..labels.cols() {
        let human = if labels.get(HUMAN, item) == 1 { PASS } else { FAIL };
        let judge = if labels.get(JUDGE, item) == 1 { PASS } else { FAIL };
        counts[human][judge] += 1;
        matrix.set(human, judge, counts[human][judge]);
    }
    counts
}

/// Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
/// always give the same single label, where the formula would divide by zero.
fn agreement(counts: &Counts) -> Agreement {
    let n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1];
    let agree = counts[0][0] + counts[1][1];
    let human_pass = counts[0][0] + counts[0][1];
    let judge_pass = counts[0][0] + counts[1][0];
    // By chance both say pass with probability (human_pass / n) * (judge_pass / n), and likewise for fail.
    let chance = human_pass * judge_pass + (n - human_pass) * (n - judge_pass); // times n * n
    let observed = agree as f64 / n as f64;
    let expected = chance as f64 / (n * n) as f64;
    if chance == n * n {
        return Agreement { observed, expected, kappa: 0.0 };
    }
    Agreement { observed, expected, kappa: (agree * n - chance) as f64 / (n * n - chance) as f64 }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Agree");
    t.legend("rejected", "Disagree");
    let human = input["human"].as_i64_vec();
    let judge = if input.contains("judge") {
        input["judge"].as_i64_vec()
    } else {
        let mut prng = Prng::new(input["seed"].as_u64());
        biased_judge(&human, input["pass_to_fail"].as_i64(), input["fail_to_pass"].as_i64(), &mut prng)
    };
    let n = human.len();
    let columns: Vec<String> = (0..n).map(|i| (i + 1).to_string()).collect();
    let mut labels = t.table("labels", &["human", "judge"], &columns);
    for item in 0..n {
        labels.set(HUMAN, item, human[item]);
        labels.set(JUDGE, item, judge[item]);
        labels.mark(JUDGE, item, if judge[item] == human[item] { "done" } else { "rejected" });
    }
    let mut matrix = t.table("confusion matrix", &["human: pass", "human: fail"], &["judge: pass", "judge: fail"]);
    for row in 0..2 {
        for column in 0..2 {
            matrix.set(row, column, 0);
            matrix.mark(row, column, if row == column { "done" } else { "rejected" });
        }
    }
    let counts = confusion(&labels, &mut matrix);
    let result = agreement(&counts);
    t.set("raw agreement", result.observed);
    t.set("agreement by chance", result.expected);
    t.set("kappa", result.kappa);
    let agree = counts[PASS][PASS] + counts[FAIL][FAIL];
    t.note(format!(
        "The judge agrees with the human on {agree} of {n} items. Labellers who pass {} and {} of {n} would agree on \
         about {} by chance alone",
        counts[PASS][PASS] + counts[PASS][FAIL],
        counts[PASS][PASS] + counts[FAIL][PASS],
        (result.expected * n as f64 + 0.5) as i64
    ));
    if counts[FAIL][PASS] > counts[PASS][FAIL] && counts[FAIL][PASS] * 2 >= counts[FAIL][PASS] + counts[FAIL][FAIL] {
        t.note(format!(
            "The judge is lenient: it passes {} of the {} items the human failed",
            counts[FAIL][PASS],
            counts[FAIL][PASS] + counts[FAIL][FAIL]
        ));
    }
}
