//! TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
//! right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
//! every step the estimate of the state it left moves towards the reward plus the estimate of the
//! state it reached: the target is bootstrapped from the estimates themselves.

use algoviz::prelude::*;

/// A learning rate as at most two decimals, e.g. 0.1 or 0.05.
fn rate_label(rate: f64) -> String {
    let hundredths = (rate * 100.0 + 0.5) as i64;
    let whole = hundredths / 100;
    let fraction = hundredths % 100;
    if fraction % 10 == 0 {
        return format!("{}.{}", whole, fraction / 10);
    }
    format!("{}.{}{}", whole, if fraction < 10 { "0" } else { "" }, fraction)
}

fn column_names(rates: &[f64]) -> Vec<String> {
    rates.iter().map(|&rate| format!("α = {}", rate_label(rate))).collect()
}

fn state_labels(chain: &TracedGraph) -> Vec<String> {
    (1..chain.size() - 1).map(|s| chain.label(s).to_string()).collect()
}

fn with_true(columns: &[String]) -> Vec<String> {
    let mut all = vec!["true".to_string()];
    all.extend(columns.iter().cloned());
    all
}

/// Estimates of every state's value, one set per learning rate, all learning from the same walks.
/// Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
struct RandomWalk<'a> {
    chain: &'a TracedGraph,
    rates: Vec<f64>,
    prng: Prng,
    t: &'a Tracer,
    n: usize,
    columns: Vec<String>,
    table: TracedGrid,
    chart: TracedPlot,
    value: Vec<Vec<f64>>,
}

impl<'a> RandomWalk<'a> {
    fn new(chain: &'a TracedGraph, rates: Vec<f64>, seed: u64, t: &'a Tracer) -> RandomWalk<'a> {
        let n = chain.size() - 2;
        let columns = column_names(&rates);
        let table = t.table("values", &state_labels(chain), &with_true(&columns));
        let chart = t.plot("error", &columns, "episode", "mean error");
        let mut walk =
            RandomWalk { chain, rates, prng: Prng::new(seed), t, n, columns, table, chart, value: Vec::new() };
        // Every estimate starts at 0.5; the ends are worth nothing once reached.
        for _ in 0..walk.rates.len() {
            let mut v = vec![0.5; n + 2];
            v[0] = 0.0;
            v[n + 1] = 0.0;
            walk.value.push(v);
        }
        for s in 1..=n {
            walk.table.set_real(s - 1, 0, walk.true_value(s));
            for k in 0..walk.rates.len() {
                walk.table.set_real(s - 1, k + 1, walk.value[k][s]);
            }
            chain.set_value(s, walk.value[0][s]);
        }
        chain.label_edge(n, n + 1, "+1");
        walk
    }

    /// Run the episodes. The first `shown` are recorded step by step, the rest only every
    /// `every` episodes, by what they changed.
    fn learn(&mut self, episodes: i64, shown: i64, every: i64) {
        let mut on_screen = self.value.clone();
        for episode in 1..=episodes {
            if episode <= shown {
                self.t.set("episode", episode);
                self.run_episode();
                self.plot_errors(episode);
                if episode == 1 {
                    self.first_lesson();
                }
                if episode == shown && shown < episodes {
                    self.t.note(format!(
                        "From here on the trace skips ahead, showing the estimates every {every} episodes"
                    ));
                    on_screen = self.value.clone();
                    self.t.pause(); // the episodes run on, but their steps are not recorded
                }
            } else {
                self.run_episode();
                if episode % every == 0 || episode == episodes {
                    self.t.resume();
                    self.t.set("episode", episode);
                    self.show_changes(&on_screen);
                    self.plot_errors(episode);
                    on_screen = self.value.clone();
                    self.t.pause();
                }
            }
        }
        self.t.resume();
    }

    /// The chance of leaving by the right end from state s: s / (n + 1).
    fn true_value(&self, s: usize) -> f64 {
        s as f64 / (self.n + 1) as f64
    }

    /// The mean distance of the estimates for rate k from the true values.
    fn error(&self, k: usize) -> f64 {
        let mut total = 0.0;
        for s in 1..=self.n {
            total += (self.value[k][s] - self.true_value(s)).abs();
        }
        total / self.n as f64
    }

    /// Walk from the middle to an end, updating after every step. Returns the steps taken.
    fn run_episode(&mut self) -> i64 {
        let n = self.n;
        let mut s = n.div_ceil(2);
        self.chain.mark_node(s, "active");
        let mut steps = 0;
        while 0 < s && s <= n {
            let step = self.prng.next_int(2);
            let after = if step == 0 { s - 1 } else { s + 1 };
            self.chain.mark_node(s, "idle");
            self.chain.mark_node(after, "active");
            let reward = if after == n + 1 { 1.0 } else { 0.0 };
            for k in 0..self.rates.len() {
                let target = reward + self.value[k][after]; // bootstrapped: the reward plus the estimate of where the walk went
                let delta = target - self.value[k][s];
                self.t.set(format!("TD error, {}", self.columns[k]), delta);
                self.value[k][s] += self.rates[k] * delta;
                self.table.set_real(s - 1, k + 1, self.value[k][s]);
            }
            self.chain.set_value(s, self.value[0][s]);
            s = after;
            steps += 1;
        }
        self.chain.mark_node(s, "idle");
        for k in 0..self.rates.len() {
            self.t.set(format!("TD error, {}", self.columns[k]), Json::Null);
        }
        steps
    }

    /// After the first episode, say which estimates moved, if only one did.
    fn first_lesson(&self) {
        let mut changed = Vec::new();
        for s in 1..=self.n {
            if self.value[0][s] != 0.5 {
                changed.push(s);
            }
        }
        if changed.len() == 1 {
            self.t.note(format!(
                "Only {} changed: with every estimate at 0.5 and no reward on the way, the TD error is 0 until the \
                 walk reaches an end",
                self.chain.label(changed[0])
            ));
        }
    }

    fn plot_errors(&self, episode: i64) {
        for k in 0..self.rates.len() {
            self.chart.add(&self.columns[k], episode, self.error(k));
        }
    }

    /// Bring the table and the chain up to date, given the estimates they showed last.
    fn show_changes(&mut self, on_screen: &[Vec<f64>]) {
        for s in 1..=self.n {
            for k in 0..self.rates.len() {
                if self.value[k][s] != on_screen[k][s] {
                    self.table.set_real(s - 1, k + 1, self.value[k][s]);
                }
            }
            if self.value[0][s] != on_screen[0][s] {
                self.chain.set_value(s, self.value[0][s]);
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Walker");
    let chain = t.graph("chain", &input["chain"]);
    let rates = input["rates"].as_f64_vec();
    let mut walk = RandomWalk::new(&chain, rates, input["seed"].as_u64(), t);
    walk.learn(input["episodes"].as_i64(), input["shown"].as_i64(), input["every"].as_i64());
}
