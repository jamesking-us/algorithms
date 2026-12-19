//! Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
//! test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
//! between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
//! down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
//! rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
//! task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
//! rule from the shared Prng.

use algoviz::prelude::*;

const ONLY_A: usize = 1; // rows of the outcomes table, between "both pass" and "both fail"
const ONLY_B: usize = 2;
const BETTER: i64 = 1; // how a test ends
const NO_BETTER: i64 = -1;
const UNDECIDED: i64 = 0;
const PEEKING: usize = 0; // the rows of the table of experiments
const ONCE: usize = 1;
const SEQUENTIAL: usize = 2;
const FIXED_CAP: i64 = 600; // the largest fixed-size test searched for

struct Outcome {
    a: i64, // 1 if the first system passed the task, else 0
    b: i64,
}

/// The systems and the test's settings, as the input gives them.
struct Setup {
    limit: i64,
    skill_a: i64,
    skill_b: i64,
    luck: i64,
    p1: f64,
    alpha: f64,
    beta: f64,
}

impl Setup {
    fn new(input: &Json) -> Setup {
        Setup {
            limit: input["limit"].as_i64(),
            skill_a: input["skill_a"].as_i64(),
            skill_b: input["skill_b"].as_i64(),
            luck: input["luck"].as_i64(),
            p1: input["margin"].as_i64() as f64 / 100.0,
            alpha: input["alpha"].as_i64() as f64 / 100.0,
            beta: input["beta"].as_i64() as f64 / 100.0,
        }
    }
}

/// Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
/// it when its skill, moved up or down by as much as `luck`, is above the difficulty.
fn run_task(skill_a: i64, skill_b: i64, luck: i64, prng: &mut Prng) -> Outcome {
    let difficulty = prng.next_int(100i64);
    let luck_a = prng.next_int(2 * luck + 1) - luck;
    let luck_b = prng.next_int(2 * luck + 1) - luck;
    Outcome {
        a: if skill_a + luck_a > difficulty { 1 } else { 0 },
        b: if skill_b + luck_b > difficulty { 1 } else { 0 },
    }
}

/// The chance of k or more successes in n tries that each succeed with chance p: the sum of the
/// binomial terms from n down to k, each made from the one above it.
fn upper_tail(n: i64, k: i64, p: f64) -> f64 {
    let mut term = 1.0;
    for _ in 0..n {
        term *= p; // p^n, the chance that every try succeeds
    }
    let mut total = 0.0;
    let mut j = n;
    while j >= k {
        total += term;
        term = term * j as f64 / (n - j + 1) as f64 * (1.0 - p) / p;
        j -= 1;
    }
    total
}

/// The smallest number of disagreements at which a test planned in advance has the same two error
/// rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
/// reaches with probability at most alpha, and it must then catch a real margin with probability at
/// least 1 - beta. Returns 0 if none up to FIXED_CAP does.
fn fixed_size(p1: f64, alpha: f64, beta: f64) -> i64 {
    for n in 1..=FIXED_CAP {
        // Walk c down from n while the chance of c or more wins by luck stays within alpha.
        let mut null_term = 1.0;
        let mut real_term = 1.0;
        for _ in 0..n {
            null_term *= 0.5;
            real_term *= p1;
        }
        let mut null_tail = 0.0;
        let mut power = 0.0;
        let mut c = n;
        while c >= 0 && null_tail + null_term <= alpha {
            null_tail += null_term;
            power += real_term;
            null_term = null_term * c as f64 / (n - c + 1) as f64;
            real_term = real_term * c as f64 / (n - c + 1) as f64 * (1.0 - p1) / p1;
            c -= 1;
        }
        if power >= 1.0 - beta {
            return n;
        }
    }
    0
}

/// Wald's test between "B wins half the disagreements" and "B wins p1 of them".
struct Sprt {
    win: f64,    // what a disagreement B wins adds to the ratio
    loss: f64,   // what one A wins adds: a negative number
    accept: f64, // at or above this: B is better
    reject: f64, // at or below this: B is no better
    ratio: f64,
}

impl Sprt {
    fn new(p1: f64, alpha: f64, beta: f64) -> Sprt {
        Sprt {
            win: fmath::log(p1 / 0.5),
            loss: fmath::log((1.0 - p1) / 0.5),
            accept: fmath::log((1.0 - beta) / alpha),
            reject: fmath::log(beta / (1.0 - alpha)),
            ratio: 0.0,
        }
    }

    /// Take in one task and say whether the test has ended.
    fn update(&mut self, a: i64, b: i64) -> i64 {
        if b > a {
            self.ratio += self.win;
        } else if a > b {
            self.ratio += self.loss;
        }
        if self.ratio >= self.accept {
            return BETTER;
        }
        if self.ratio <= self.reject {
            return NO_BETTER;
        }
        UNDECIDED
    }
}

/// A probability to three decimal places, written the same way in every language.
fn thousandths(value: f64) -> String {
    let shown = (value * 1000.0 + 0.5) as i64;
    format!("{}.{:03}", shown / 1000, shown % 1000)
}

struct Ended {
    verdict: i64,
    tasks: i64,  // tasks used
    wins_a: i64, // disagreements that went to A
    wins_b: i64,
}

/// Run tasks until the ratio crosses a boundary or the limit is reached.
fn sequential_test(
    sprt: &mut Sprt,
    setup: &Setup,
    prng: &mut Prng,
    outcomes: &mut TracedGrid,
    chart: &TracedPlot,
) -> Ended {
    let mut counts = [0i64; 4];
    let mut verdict = UNDECIDED;
    let mut tasks = 0;
    while tasks < setup.limit && verdict == UNDECIDED {
        let o = run_task(setup.skill_a, setup.skill_b, setup.luck, prng);
        tasks += 1;
        let row = (2 * (1 - o.a) + (1 - o.b)) as usize;
        counts[row] += 1;
        outcomes.set(row, 0, counts[row]);
        verdict = sprt.update(o.a, o.b);
        chart.add("evidence", tasks, sprt.ratio);
    }
    Ended { verdict, tasks, wins_a: counts[ONLY_A], wins_b: counts[ONLY_B] }
}

fn show_sequential(input: &Json, t: &Tracer) {
    t.legend("active", "A disagreement: counts as evidence");
    let setup = Setup::new(input);
    let limit = setup.limit;
    let mut sprt = Sprt::new(setup.p1, setup.alpha, setup.beta);
    let mut outcomes = t.table("outcomes", &["both pass", "only A", "only B", "both fail"], &["tasks"]);
    outcomes.mark(ONLY_A, 0, "active");
    outcomes.mark(ONLY_B, 0, "active");
    let chart =
        t.plot("log likelihood ratio", &["evidence", "B is better", "B is no better"], "task", "log likelihood ratio");
    chart.add("B is better", 0, sprt.accept);
    chart.add("B is better", limit, sprt.accept);
    chart.add("B is no better", 0, sprt.reject);
    chart.add("B is no better", limit, sprt.reject);
    chart.add("evidence", 0, 0.0);
    let planned = fixed_size(setup.p1, setup.alpha, setup.beta);
    t.set(
        "a fixed-size test needs (disagreements)",
        if planned > 0 { Json::from(planned) } else { Json::from(format!("more than {FIXED_CAP}")) },
    );
    t.note(
        "Each task only B passes moves the evidence up, each task only A passes moves it down further, and a task \
         both pass or both fail leaves it where it is. The test stops at the first line it reaches",
    );
    let mut prng = Prng::new(input["seed"].as_u64());
    let ended = sequential_test(&mut sprt, &setup, &mut prng, &mut outcomes, &chart);
    t.set("tasks used", ended.tasks);
    t.set("disagreements used", ended.wins_a + ended.wins_b);
    let tasks = ended.tasks;
    let split = format!("{} of the {} disagreements went to B", ended.wins_b, ended.wins_a + ended.wins_b);
    if ended.verdict == BETTER {
        t.set("verdict", "B is better");
        t.note(format!("After {tasks} tasks {split} and the evidence crosses the upper line: stop and call B better"));
    } else if ended.verdict == NO_BETTER {
        t.set("verdict", "B is no better");
        t.note(format!(
            "After {tasks} tasks {split} and the evidence crosses the lower line: stop and call B no better"
        ));
    } else {
        t.set("verdict", "undecided");
        t.note(format!(
            "The limit of {limit} tasks is reached with the evidence still between the lines: {split}, too close to \
             either claim to settle it"
        ));
    }
}

struct Experiment {
    stopped_at: i64,  // the task at which a peeker stops, 0 if never
    once: bool,       // one test at the end calls B better
    sequential: bool, // the sequential test does
    p_value: f64,     // at the end
}

/// One experiment of `limit` tasks, read three ways. With a chart, the p-value is drawn after every
/// disagreement.
fn one_experiment(setup: &Setup, prng: &mut Prng, chart: Option<&TracedPlot>) -> Experiment {
    let mut sprt = Sprt::new(setup.p1, setup.alpha, setup.beta);
    let mut sequential = UNDECIDED;
    let mut wins_a = 0;
    let mut wins_b = 0;
    let mut stopped_at = 0;
    let mut p_value = 1.0;
    for task in 1..=setup.limit {
        let o = run_task(setup.skill_a, setup.skill_b, setup.luck, prng);
        if sequential == UNDECIDED {
            sequential = sprt.update(o.a, o.b);
        }
        if o.a == o.b {
            continue;
        }
        if o.b > o.a {
            wins_b += 1;
        } else {
            wins_a += 1;
        }
        // The ordinary test: how often would chance alone give B this many of the disagreements?
        p_value = upper_tail(wins_a + wins_b, wins_b, 0.5);
        if let Some(chart) = chart {
            chart.add("p-value", task, p_value);
        }
        if stopped_at == 0 && p_value < setup.alpha {
            stopped_at = task;
        }
    }
    Experiment { stopped_at, once: p_value < setup.alpha, sequential: sequential == BETTER, p_value }
}

fn show_peeking(input: &Json, t: &Tracer) {
    let setup = Setup::new(input);
    let (alpha, limit) = (setup.alpha, setup.limit);
    let experiments = input["experiments"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let first = t.plot("p-value in experiment 1", &["p-value", "threshold"], "task", "p-value");
    first.add("threshold", 0, alpha);
    first.add("threshold", limit, alpha);
    let mut declared = t.table(
        "experiments that call B better",
        &["peek after every task", "one test at the end", "sequential test"],
        &["count", "percent"],
    );
    let rate = t.plot(
        "called better (percent of experiments)",
        &["peeking", "one test", "sequential"],
        "experiments",
        "percent",
    );
    let mut counts = [0i64; 3];
    let mut shown = [-1i64; 3];
    let batch = (experiments / 15).max(1);
    for e in 1..=experiments {
        let x = one_experiment(&setup, &mut prng, if e == 1 { Some(&first) } else { None });
        if e == 1 && x.stopped_at > 0 {
            t.note(format!(
                "Experiment 1: after task {} the p-value is below {}. Someone who checks after every task stops here \
                 and reports that B is better. Left to run, the same experiment ends with p = {}",
                x.stopped_at,
                thousandths(alpha),
                thousandths(x.p_value)
            ));
        } else if e == 1 {
            t.note(format!(
                "Experiment 1: the p-value never drops below {}, so checking after every task changes nothing this \
                 time. It ends with p = {}",
                thousandths(alpha),
                thousandths(x.p_value)
            ));
        }
        if x.stopped_at > 0 {
            counts[PEEKING] += 1;
        }
        if x.once {
            counts[ONCE] += 1;
        }
        if x.sequential {
            counts[SEQUENTIAL] += 1;
        }
        if e == 1 || e % batch == 0 || e == experiments {
            t.set("experiments", e);
            for row in 0..3 {
                if counts[row] != shown[row] {
                    declared.set(row, 0, counts[row]);
                    shown[row] = counts[row];
                }
            }
            rate.add("peeking", e, 100.0 * counts[PEEKING] as f64 / e as f64);
            rate.add("one test", e, 100.0 * counts[ONCE] as f64 / e as f64);
            rate.add("sequential", e, 100.0 * counts[SEQUENTIAL] as f64 / e as f64);
        }
    }
    for (row, &count) in counts.iter().enumerate() {
        declared.set(row, 1, (200 * count + experiments) / (2 * experiments));
    }
    let same = setup.skill_a == setup.skill_b;
    t.note(format!(
        "Of {experiments} experiments, checking after every task calls B better in {}, one test at the end in {} and \
         the sequential test in {}. {}",
        counts[PEEKING],
        counts[ONCE],
        counts[SEQUENTIAL],
        if same {
            "The two systems are the same, so every one of those is a false alarm"
        } else {
            "The two systems really differ here, so these are not all false alarms"
        }
    ));
}

pub fn run(input: &Json, t: &Tracer) {
    if input["mode"].as_str() == "peeking" {
        show_peeking(input, t);
    } else {
        show_sequential(input, t);
    }
}
