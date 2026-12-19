//! False discovery control: a new version is compared with the old one on many metrics at once, and each
//! comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
//! divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
//! p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
//! of false discoveries among what it declares. The pass and fail results are illustrative, made by a
//! stated rule from the shared Prng, and which metrics really changed is known only because of that.

use algoviz::prelude::*;

const NAMES: &str = "ABCDEFGHIJKLMNOPQRST";
// The rows of the table.
const REAL: usize = 0;
const OLD_ONLY: usize = 1;
const NEW_ONLY: usize = 2;
const P_VALUE: usize = 3;
const RANK: usize = 4;
const PLAIN: usize = 5;
const BONFERRONI: usize = 6;
const HOCHBERG: usize = 7;

struct Disagreements {
    old_only: i64, // tasks only the old version passed
    new_only: i64,
}

/// Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task has
/// a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much as
/// `luck`, is above it; the new version's skill is higher by `lift`.
fn disagreements(tasks: i64, skill: i64, lift: i64, luck: i64, prng: &mut Prng) -> Disagreements {
    let mut old_only = 0;
    let mut new_only = 0;
    for _task in 0..tasks {
        let difficulty = prng.next_int(100i64);
        let luck_old = prng.next_int(2 * luck + 1) - luck;
        let luck_new = prng.next_int(2 * luck + 1) - luck;
        let old_passes = skill + luck_old > difficulty;
        let new_passes = skill + lift + luck_new > difficulty;
        if old_passes && !new_passes {
            old_only += 1;
        } else if new_passes && !old_passes {
            new_only += 1;
        }
    }
    Disagreements { old_only, new_only }
}

/// The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
/// each disagreement would go either way like a fair coin. The p-value is the chance that a fair coin
/// splits them at least this unevenly.
fn sign_test(old_only: i64, new_only: i64) -> f64 {
    let n = old_only + new_only;
    let larger = old_only.max(new_only);
    let mut term = 1.0;
    for _ in 0..n {
        term *= 0.5; // the chance of all n going one way
    }
    let mut tail = 0.0;
    let mut j = n;
    while j >= larger {
        tail += term;
        term = term * j as f64 / (n - j + 1) as f64; // from "j go one way" to "j - 1 go one way"
        j -= 1;
    }
    (2.0 * tail).min(1.0)
}

/// The metrics in order of p-value, smallest first; of two equal ones the earlier metric first.
fn by_p_value(p: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..p.len() {
        let mut place = order.len();
        while place > 0 && p[order[place - 1]] > p[i] {
            place -= 1;
        }
        order.insert(place, i);
    }
    order
}

/// Is p at most k times the Bonferroni threshold alpha / m? Written without the division.
fn within(p: f64, k: usize, m: usize, alpha: f64) -> bool {
    p * m as f64 <= k as f64 * alpha
}

/// The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
/// threshold. Every metric up to that rank is declared, including any that are above their own line.
/// Returns 0 when no rank qualifies.
fn hochberg_cutoff(p: &[f64], order: &[usize], alpha: f64, plane: &TracedPlane, points: &[usize]) -> usize {
    let m = p.len();
    for k in (1..=m).rev() {
        let i = order[k - 1];
        plane.probe(points[i]);
        if within(p[i], k, m, alpha) {
            return k;
        }
    }
    0
}

struct Verdicts {
    found: i64,  // metrics declared
    wrong: i64,  // of those, the ones that did not really change
    missed: i64, // real changes not declared
}

/// Show one method's verdicts.
fn declare(table: &mut TracedGrid, row: usize, declared: &[bool], real: &[i64]) -> Verdicts {
    let mut v = Verdicts { found: 0, wrong: 0, missed: 0 };
    for i in 0..declared.len() {
        if declared[i] {
            v.found += 1;
            table.set_text(row, i, "yes");
            if real[i] == 1 {
                table.mark(row, i, "done");
            } else {
                v.wrong += 1;
                table.mark(row, i, "target");
            }
        } else if real[i] == 1 {
            v.missed += 1;
            table.set_text(row, i, "miss");
            table.mark(row, i, "frontier");
        }
    }
    v
}

fn summary(v: &Verdicts) -> String {
    format!("{} declared, {} false, {} missed", v.found, v.wrong, v.missed)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Really changed");
    t.legend("done", "Declared, and real");
    t.legend("target", "Declared, but nothing changed: a false discovery");
    t.legend("frontier", "A real change that was missed");
    t.legend("visited", "Uncorrected line");
    t.legend("tree", "Bonferroni line");
    t.legend("pivot", "Benjamini-Hochberg line");
    let real = input["real"].as_i64_vec();
    let given = input["given"].as_i64_vec();
    let m = real.len();
    let alpha = input["alpha"].as_i64() as f64 / 100.0;
    let names: Vec<String> = NAMES[..m].chars().map(|c| c.to_string()).collect();
    let mut table = t.table(
        "metrics",
        &[
            "really changed",
            "only old passes",
            "only new passes",
            "p-value (%)",
            "rank",
            "uncorrected",
            "Bonferroni",
            "Benjamini-Hochberg",
        ],
        &names,
    );
    let mut plane = t.plane("sorted p-values", &input["plane"]);
    let top = plane.y_max();

    // One p-value per metric.
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut p: Vec<f64> = Vec::new();
    for i in 0..m {
        if real[i] == 1 {
            table.set_text(REAL, i, "yes");
            table.mark(REAL, i, "path");
        }
        if !given.is_empty() {
            p.push(given[i] as f64 / 10000.0);
        } else {
            let d = disagreements(
                input["tasks"].as_i64(),
                input["skill"].as_i64(),
                if real[i] == 1 { input["lift"].as_i64() } else { 0 },
                input["luck"].as_i64(),
                &mut prng,
            );
            table.set(OLD_ONLY, i, d.old_only);
            table.set(NEW_ONLY, i, d.new_only);
            p.push(sign_test(d.old_only, d.new_only));
        }
        let percent = 100.0 * p[i];
        if percent < 0.01 {
            table.set_text(P_VALUE, i, "<.01");
        } else if percent < 10.0 {
            table.set_real(P_VALUE, i, (percent * 100.0 + 0.5) as i64 as f64 / 100.0); // two decimal places
        } else {
            table.set(P_VALUE, i, (percent + 0.5) as i64);
        }
    }

    // Sort them, and draw each against its rank with the three lines it may be held to.
    let order = by_p_value(&p);
    let mf = m as f64;
    plane.path("uncorrected line", &[(0.0, 100.0 * alpha), (mf + 1.0, 100.0 * alpha)], false, "visited");
    plane.path("Bonferroni line", &[(0.0, 100.0 * alpha / mf), (mf + 1.0, 100.0 * alpha / mf)], false, "tree");
    plane.path("Benjamini-Hochberg line", &[(0.0, 0.0), (mf, 100.0 * alpha)], false, "pivot");
    let mut points = vec![0usize; m];
    let mut above = 0;
    for k in 1..=m {
        let i = order[k - 1];
        table.set(RANK, i, k);
        let mut height = 100.0 * p[i];
        if height > top {
            height = top;
            above += 1;
        }
        points[i] = plane.add_with(k as f64, height, names[i].as_str(), "dot");
        if real[i] == 1 {
            plane.mark(points[i], "path");
        }
    }
    if above > 0 {
        t.note(format!("The {above} largest p-values are above the top of the chart and sit on its upper edge"));
    }

    let plain: Vec<bool> = (0..m).map(|i| within(p[i], m, m, alpha)).collect();
    t.set("uncorrected", summary(&declare(&mut table, PLAIN, &plain, &real)));

    let bonferroni: Vec<bool> = (0..m).map(|i| within(p[i], 1, m, alpha)).collect();
    t.set("Bonferroni", summary(&declare(&mut table, BONFERRONI, &bonferroni, &real)));

    let cutoff = hochberg_cutoff(&p, &order, alpha, &plane, &points);
    t.set("Benjamini-Hochberg cutoff rank", cutoff);
    let mut hochberg = vec![false; m];
    let mut rescued = 0;
    for k in 1..=cutoff {
        let i = order[k - 1];
        hochberg[i] = true;
        if !within(p[i], k, m, alpha) {
            rescued += 1;
        }
    }
    t.set("Benjamini-Hochberg", summary(&declare(&mut table, HOCHBERG, &hochberg, &real)));
    if cutoff == 0 {
        t.note(
            "Walking down from the largest p-value, none is under the sloping line at its own rank: \
             Benjamini-Hochberg declares nothing",
        );
    } else if rescued > 0 {
        t.note(format!(
            "The p-value at rank {cutoff} is the largest one under the sloping line, so everything up to rank \
             {cutoff} is declared, including {rescued} above the line at {} own rank",
            if rescued == 1 { "its" } else { "their" }
        ));
    } else {
        t.note(format!(
            "The p-value at rank {cutoff} is the largest one under the sloping line, so the {cutoff} smallest are \
             declared"
        ));
    }
}
