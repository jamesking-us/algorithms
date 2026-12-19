//! Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.

use algoviz::prelude::*;

// The columns of the table.
const RATE: usize = 0;
const PULLS: usize = 1;
const WINS: usize = 2;
const ESTIMATE: usize = 3;
const BOUND: usize = 4;

/// The square root by Newton's iteration, written out so that every language computes the same digits.
/// In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..40 {
        root = (root + value / root) / 2.0;
    }
    root
}

fn arm_name(arm: usize) -> String {
    ((b'A' + arm as u8) as char).to_string()
}

/// Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise.
struct Bandit<'a> {
    rates: Vec<f64>,
    strategy: String,
    epsilon: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    pulls: Vec<i64>,
    wins: Vec<i64>,
    estimate: Vec<f64>,
    bound: Vec<f64>,
    total: i64, // pulls so far, over all arms
    table: TracedGrid,
}

impl<'a> Bandit<'a> {
    fn new(rates: Vec<f64>, strategy: String, epsilon: f64, prng: &'a mut Prng, t: &'a Tracer) -> Bandit<'a> {
        let n = rates.len();
        let table = t.table("arms", &names(n), &columns(&strategy));
        let mut bandit = Bandit {
            rates,
            strategy,
            epsilon,
            prng,
            t,
            pulls: vec![0; n],
            wins: vec![0; n],
            estimate: vec![0.0; n],
            bound: vec![0.0; n],
            total: 0,
            table,
        };
        for arm in 0..bandit.arms() {
            bandit.table.set_real(arm, RATE, bandit.rates[arm]);
        }
        bandit
    }

    /// Choose an arm, pull it and learn from what it paid. Returns the arm.
    fn pull(&mut self) -> usize {
        let arm = if self.strategy == "ucb1" { self.choose_ucb1() } else { self.choose_epsilon_greedy() };
        self.table.mark(arm, ESTIMATE, "active");
        let won = self.prng.next_double() < self.rates[arm];
        self.total += 1;
        self.pulls[arm] += 1;
        self.table.set(arm, PULLS, self.pulls[arm]);
        if won {
            self.wins[arm] += 1;
            self.table.set(arm, WINS, self.wins[arm]);
        }
        self.estimate[arm] = self.wins[arm] as f64 / self.pulls[arm] as f64;
        self.table.set_real(arm, ESTIMATE, self.estimate[arm]);
        self.table.mark(arm, ESTIMATE, "idle");
        arm
    }

    /// Bring the table up to date, given what it showed last.
    fn show(&mut self, shown_pulls: &[i64], shown_wins: &[i64], shown_bound: &[f64]) {
        for arm in 0..self.arms() {
            if self.pulls[arm] != shown_pulls[arm] {
                self.table.set(arm, PULLS, self.pulls[arm]);
                self.table.set_real(arm, ESTIMATE, self.estimate[arm]);
            }
            if self.wins[arm] != shown_wins[arm] {
                self.table.set(arm, WINS, self.wins[arm]);
            }
            if self.strategy == "ucb1" && self.bound[arm] != shown_bound[arm] {
                self.table.set_real(arm, BOUND, self.bound[arm]);
            }
        }
    }

    fn arms(&self) -> usize {
        self.rates.len()
    }

    /// The arm with the highest estimate, the first of them if several are equal.
    fn best_estimate(&self) -> usize {
        let mut best = 0;
        for arm in 1..self.arms() {
            if self.estimate[arm] > self.estimate[best] {
                best = arm;
            }
        }
        best
    }

    /// Usually the arm that has paid best so far; with chance epsilon, any arm at random.
    fn choose_epsilon_greedy(&mut self) -> usize {
        if self.prng.next_double() < self.epsilon {
            self.t.note("A random arm this time, to explore");
            return self.prng.next_int(self.arms());
        }
        self.best_estimate()
    }

    /// Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
    ///
    /// The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
    /// shrinks as the arm is tried, so no arm is given up on for good.
    fn choose_ucb1(&mut self) -> usize {
        for arm in 0..self.arms() {
            if self.pulls[arm] == 0 {
                return arm;
            }
        }
        let mut best = 0;
        for arm in 0..self.arms() {
            let bonus = square_root(2.0 * fmath::log(self.total as f64) / self.pulls[arm] as f64);
            self.bound[arm] = self.estimate[arm] + bonus;
            self.table.set_real(arm, BOUND, self.bound[arm]);
            if self.bound[arm] > self.bound[best] {
                best = arm;
            }
        }
        best
    }
}

fn names(arms: usize) -> Vec<String> {
    (0..arms).map(arm_name).collect()
}

fn columns(strategy: &str) -> Vec<&'static str> {
    let mut labels = vec!["true rate", "pulls", "wins", "estimate"];
    if strategy == "ucb1" {
        labels.push("bound");
    }
    labels
}

/// The regret to one decimal place.
fn regret_text(regret: f64) -> String {
    let tenths = (regret * 10.0 + 0.5) as i64;
    format!("{}.{}", tenths / 10, tenths % 10)
}

/// Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
/// date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
///
/// Regret is what was lost against always pulling the best arm: the best rate minus the rate of
/// the arm pulled, added up. Returns how often each arm was pulled.
fn play(rates: &[f64], strategy: &str, epsilon: f64, pulls: i64, shown: i64, seed: u64, t: &Tracer) -> Vec<i64> {
    let mut prng = Prng::new(seed);
    let mut bandit = Bandit::new(rates.to_vec(), strategy.to_string(), epsilon, &mut prng, t);
    let chart = t.plot("regret", &["regret"], "pulls", "regret");
    let mut best = 0;
    for arm in 1..rates.len() {
        if rates[arm] > rates[best] {
            best = arm;
        }
    }
    let mut regret = 0.0;
    let mut next_report = 25;
    let mut shown_pulls = bandit.pulls.clone();
    let mut shown_wins = bandit.wins.clone();
    let mut shown_bound = bandit.bound.clone();
    if shown == 0 {
        t.pause();
    }
    for n in 1..=pulls {
        let arm = bandit.pull();
        regret += rates[best] - rates[arm];
        if n <= shown {
            t.set("pulls", n);
        }
        t.resume(); // if it was paused: what follows is recorded
        if n % 10 == 0 {
            chart.add("regret", n, regret);
        }
        if n > shown && (n >= next_report || n == pulls) {
            t.set("pulls", n);
            bandit.show(&shown_pulls, &shown_wins, &shown_bound);
            shown_pulls = bandit.pulls.clone();
            shown_wins = bandit.wins.clone();
            shown_bound = bandit.bound.clone();
            while next_report <= n {
                next_report *= 2;
            }
        }
        if n == shown {
            t.note("From here on the table is brought up to date after 25, 50, 100 pulls and so on");
            shown_pulls = bandit.pulls.clone();
            shown_wins = bandit.wins.clone();
            shown_bound = bandit.bound.clone();
        }
        if n >= shown {
            t.pause(); // the next pull runs, but is not recorded step by step
        }
    }
    t.resume();
    t.note(format!(
        "After {} pulls the best arm, {}, had {} of them. Expected winnings lost to the other arms: {}",
        pulls,
        arm_name(best),
        bandit.pulls[best],
        regret_text(regret)
    ));
    bandit.pulls
}

pub fn run(input: &Json, t: &Tracer) {
    let rates = input["arms"].as_f64_vec();
    play(
        &rates,
        input["strategy"].as_str(),
        input["epsilon"].as_f64(),
        input["pulls"].as_i64(),
        input["shown_pulls"].as_i64(),
        input["seed"].as_u64(),
        t,
    );
}
