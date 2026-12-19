//! Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
//! To see how far that difference could be an accident of which tasks were in the set, draw a new set of
//! the same size from the tasks, with replacement, many times, and recompute the difference each time. The
//! spread of those differences gives a confidence interval, and the share of resamples in which the first
//! system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
//! system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
//! a stated rule from the shared Prng.

use algoviz::prelude::*;

const BINS: usize = 17; // bars of the histogram
const TASKS: usize = 0; // the columns of the outcomes table
const DRAWN: usize = 1;
const DETAILED: i64 = 4; // resamples shown one at a time

type Counts = [i64; 4];

struct Outcomes {
    a: Vec<i64>, // 1 where the first system passed the task, else 0
    b: Vec<i64>,
}

/// Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system passes
/// it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both systems meet
/// the same difficulty, which is what makes their outcomes go together.
fn make_outcomes(tasks: i64, skill_a: i64, skill_b: i64, luck: i64, prng: &mut Prng) -> Outcomes {
    let mut made = Outcomes { a: Vec::new(), b: Vec::new() };
    for _ in 0..tasks {
        let difficulty = prng.next_int(100i64);
        let luck_a = prng.next_int(2 * luck + 1) - luck;
        let luck_b = prng.next_int(2 * luck + 1) - luck;
        made.a.push(if skill_a + luck_a > difficulty { 1 } else { 0 });
        made.b.push(if skill_b + luck_b > difficulty { 1 } else { 0 });
    }
    made
}

/// The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both passed,
/// only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B passed, B failed.
fn count_outcomes(a: &[i64], b: &[i64], paired: bool) -> Counts {
    let mut counts = [0; 4];
    for i in 0..a.len() {
        if paired {
            counts[(2 * (1 - a[i]) + (1 - b[i])) as usize] += 1;
        } else {
            counts[(1 - a[i]) as usize] += 1;
            counts[(3 - b[i]) as usize] += 1;
        }
    }
    counts
}

/// Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in the
/// order of `count_outcomes`. Paired, both systems are scored on the same draws; unpaired, each gets
/// draws of its own.
fn resample(a: &[i64], b: &[i64], paired: bool, prng: &mut Prng) -> Counts {
    let n = a.len();
    let mut drawn = [0; 4];
    for _ in 0..n {
        let i = prng.next_int(n);
        if paired {
            drawn[(2 * (1 - a[i]) + (1 - b[i])) as usize] += 1;
        } else {
            let j = prng.next_int(n);
            drawn[(1 - a[i]) as usize] += 1;
            drawn[(3 - b[j]) as usize] += 1;
        }
    }
    drawn
}

/// A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
/// "only B".
fn difference(counts: &Counts, paired: bool) -> i64 {
    if paired { counts[1] - counts[2] } else { counts[0] - counts[2] }
}

/// The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
/// Differences beyond the ends go in the end bars.
fn bin_of(value: i64, low: i64, width: i64) -> usize {
    if value < low {
        return 0;
    }
    (((value - low) / width) as usize).min(BINS - 1)
}

struct Spread {
    lower: i64, // the bounds of the middle 95% of the differences
    upper: i64,
    ahead: i64, // resamples in which A was ahead
    level: i64, // resamples in which the two were level
}

/// What the resampling draws on.
struct Views<'a> {
    bars: &'a mut TracedArray,
    outcomes: &'a mut TracedGrid,
    t: &'a Tracer,
}

/// Resample `resamples` times and summarise the differences.
fn bootstrap(made: &Outcomes, paired: bool, resamples: i64, bins: (i64, i64), prng: &mut Prng, v: Views) -> Spread {
    let Views { bars, outcomes, t } = v;
    let (a, b) = (&made.a, &made.b);
    let (low, width) = bins;
    let n = a.len() as i64;
    let mut tally = vec![0; (2 * n + 1) as usize]; // tally[d + n] counts the resamples with difference d
    let mut heights = [0i64; BINS];
    let batch = (resamples / 10).max(1);
    for r in 0..resamples {
        let drawn = resample(a, b, paired, prng);
        let d = difference(&drawn, paired);
        tally[(d + n) as usize] += 1;
        heights[bin_of(d, low, width)] += 1;
        if r < DETAILED {
            // the first few, in full
            for (row, &count) in drawn.iter().enumerate() {
                outcomes.set(row, DRAWN, count);
            }
            t.set("difference in this resample", d);
        }
        if r < DETAILED || (r + 1) % batch == 0 || r + 1 == resamples {
            t.set("resamples", r + 1);
            for (k, &height) in heights.iter().enumerate() {
                if height != bars.peek(k) {
                    bars.set(k, height);
                }
            }
        }
    }
    // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
    let skip = resamples * 25 / 1000;
    let mut lower = -n;
    let mut below = tally[0];
    while below <= skip {
        lower += 1;
        below += tally[(lower + n) as usize];
    }
    let mut upper = n;
    let mut above = tally[(2 * n) as usize];
    while above <= skip {
        upper -= 1;
        above += tally[(upper + n) as usize];
    }
    let mut ahead = 0;
    for d in 1..=n {
        ahead += tally[(d + n) as usize];
    }
    Spread { lower, upper, ahead, level: tally[n as usize] }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Counts towards the difference");
    t.legend("pivot", "No difference");
    let n = input["tasks"].as_i64();
    let paired = input["paired"].as_bool();
    let resamples = input["resamples"].as_i64();
    let low = input["low"].as_i64();
    let width = input["bin"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let made =
        make_outcomes(n, input["skill_a"].as_i64(), input["skill_b"].as_i64(), input["luck"].as_i64(), &mut prng);
    let rows = if paired {
        ["both pass", "only A", "only B", "both fail"]
    } else {
        ["A passes", "A fails", "B passes", "B fails"]
    };
    let mut outcomes = t.table("outcomes", &rows, &["tasks", "drawn"]);
    let counts = count_outcomes(&made.a, &made.b, paired);
    for (row, &count) in counts.iter().enumerate() {
        outcomes.set(row, TASKS, count);
    }
    outcomes.mark(if paired { 1 } else { 0 }, TASKS, "active");
    outcomes.mark(2, TASKS, "active");
    let observed = difference(&counts, paired);
    t.set("observed difference", observed);
    let mut bars = t.array("differences", vec![0; BINS]);
    bars.mark(bin_of(0, low, width), "pivot");
    t.note(format!(
        "Each bar counts the resamples whose difference falls in a range {width}{} wide. Bar 0 starts at {low}, and \
         the marked bar holds a difference of zero",
        if width == 1 { " task" } else { " tasks" }
    ));
    let spread = bootstrap(
        &made,
        paired,
        resamples,
        (low, width),
        &mut prng,
        Views { bars: &mut bars, outcomes: &mut outcomes, t },
    );
    bars.range("95%", bin_of(spread.lower, low, width), bin_of(spread.upper, low, width));
    t.set("interval", format!("{} to {}", spread.lower, spread.upper));
    t.set("A ahead", spread.ahead);
    let passes_a = if paired { counts[0] + counts[1] } else { counts[0] };
    let passes_b = if paired { counts[0] + counts[2] } else { counts[2] };
    let verdict = if spread.lower <= 0 && 0 <= spread.upper {
        "the interval includes 0, so this eval cannot tell the two apart"
    } else {
        "the interval excludes 0, so the difference is unlikely to be an accident of the task set"
    };
    t.note(format!(
        "A passes {passes_a} of {n} tasks and B {passes_b}: {observed} apart. In {} of {resamples}{} resamples A is \
         ahead ({} level), and 95% of the differences lie from {} to {} tasks: {verdict}",
        spread.ahead,
        if paired { " paired" } else { " unpaired" },
        spread.level,
        spread.lower,
        spread.upper
    ));
}
