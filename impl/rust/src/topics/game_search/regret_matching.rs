//! Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//!
//! After each round a player asks, for every action: how much better would I have done had I played that instead?
//! These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
//! uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
//! average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.

use algoviz::prelude::*;

type Payoff = Vec<Vec<i64>>;

/// A player's cumulative regrets and the sum of the strategies it has played.
struct Learner {
    regrets: Vec<i64>,
    strategy_sum: Vec<f64>,
}

impl Learner {
    fn new(actions: usize) -> Learner {
        Learner { regrets: vec![0; actions], strategy_sum: vec![0.0; actions] }
    }

    fn positive(&self) -> i64 {
        self.regrets.iter().filter(|&&r| r > 0).sum()
    }

    /// Each action in proportion to its positive regret; uniform when no regret is positive.
    fn strategy(&self) -> Vec<f64> {
        let total = self.positive();
        let mut mix = Vec::new();
        for &r in &self.regrets {
            if total == 0 {
                mix.push(1.0 / self.regrets.len() as f64);
            } else {
                mix.push((if r > 0 { r } else { 0 }) as f64 / total as f64);
            }
        }
        mix
    }

    /// Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret.
    fn choose(&self, prng: &mut Prng) -> usize {
        let total = self.positive();
        if total == 0 {
            return prng.next_int(self.regrets.len());
        }
        let mut ticket = prng.next_int(total);
        for (a, &regret) in self.regrets.iter().enumerate() {
            if regret > 0 {
                if ticket < regret {
                    return a;
                }
                ticket -= regret;
            }
        }
        self.regrets.len() - 1
    }

    fn average(&self, rounds: i64) -> Vec<f64> {
        self.strategy_sum.iter().map(|&s| s / rounds as f64).collect()
    }
}

/// An action drawn with probability proportional to its weight.
fn fixed_choice(prng: &mut Prng, weights: &[i64]) -> usize {
    let total: i64 = weights.iter().sum();
    let mut ticket = prng.next_int(total);
    for (a, &weight) in weights.iter().enumerate() {
        if ticket < weight {
            return a;
        }
        ticket -= weight;
    }
    weights.len() - 1
}

/// The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column (the
/// second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty list if the system
/// is singular or the answer has a negative entry.
fn equilibrium(payoff: &Payoff) -> Vec<f64> {
    let n = payoff.len();
    let mut rows: Vec<Vec<f64>> = Vec::new();
    for j in 0..n {
        let mut row: Vec<f64> = (0..n).map(|i| payoff[i][j] as f64).collect();
        row.push(-1.0);
        row.push(0.0);
        rows.push(row);
    }
    let mut last = vec![1.0; n];
    last.push(0.0);
    last.push(1.0);
    rows.push(last);
    let size = n + 1;
    for col in 0..size {
        let mut pivot = col;
        for r in col + 1..size {
            if rows[r][col].abs() > rows[pivot][col].abs() {
                pivot = r;
            }
        }
        if rows[pivot][col].abs() < 1e-12 {
            return Vec::new();
        }
        rows.swap(col, pivot);
        for r in 0..size {
            if r == col {
                continue;
            }
            let factor = rows[r][col] / rows[col][col];
            for c in col..=size {
                rows[r][c] -= factor * rows[col][c];
            }
        }
    }
    let x: Vec<f64> = (0..n).map(|i| rows[i][size] / rows[i][i]).collect();
    if x.iter().any(|&p| p < -1e-9) {
        return Vec::new();
    }
    x
}

fn percent(p: f64) -> i64 {
    (p * 100.0 + 0.5) as i64
}

fn make_bars(t: &Tracer, names: &[String], learners: usize) -> Vec<TracedArray> {
    (0..learners).map(|p| t.labelled_array(&format!("player {} regrets", p + 1), vec![0; names.len()], names)).collect()
}

fn chart_series(names: &[String]) -> Vec<String> {
    let mut series: Vec<String> = names.iter().map(|name| format!("{name} average")).collect();
    series.push(format!("{} now", names[0]));
    series
}

/// What is on screen: each learner's regrets, the strategies table and the first player's average strategy.
struct Board<'a> {
    t: &'a Tracer,
    names: Vec<String>,
    bars: Vec<TracedArray>,
    table: TracedGrid,
    chart: TracedPlot,
}

impl<'a> Board<'a> {
    fn new(t: &'a Tracer, actions: &[String], learners: usize) -> Board<'a> {
        let bars = make_bars(t, actions, learners);
        let table = t.table("strategies", &["P1 now", "P1 average", "P2 now", "P2 average"], actions);
        let chart = t.plot_with(
            "player 1 strategy",
            &chart_series(actions),
            "round",
            "probability",
            &PlotOptions { y_range: Some((0.0, 1.0)), ..Default::default() },
        );
        Board { t, names: actions.to_vec(), bars, table, chart }
    }

    fn show(&mut self, players: &[Learner], fixed: &[f64], rounds: i64) {
        self.t.set("round", rounds);
        for (p, bar) in self.bars.iter_mut().enumerate() {
            for a in 0..self.names.len() {
                bar.set(a, players[p].regrets[a]);
            }
        }
        for p in 0..2 {
            let now = if p < players.len() { players[p].strategy() } else { fixed.to_vec() };
            let average = if p < players.len() { players[p].average(rounds) } else { fixed.to_vec() };
            let row = 2 * p;
            for a in 0..self.names.len() {
                self.table.set(row, a, percent(now[a]));
                self.table.set(row + 1, a, percent(average[a]));
            }
        }
        self.plot(players, rounds);
    }

    /// Add player 1's average strategy and its current chance of rock to the chart.
    fn plot(&self, players: &[Learner], rounds: i64) {
        let average = players[0].average(rounds);
        for (a, name) in self.names.iter().enumerate() {
            self.chart.add(&format!("{name} average"), rounds, average[a]);
        }
        self.chart.add(&format!("{} now", self.names[0]), rounds, players[0].strategy()[0]);
    }
}

fn mix_text(names: &[String], mix: &[f64]) -> String {
    let mut text = String::new();
    for (a, name) in names.iter().enumerate() {
        if a > 0 {
            text += ", ";
        }
        text += &format!("{} {}%", name, percent(mix[a]));
    }
    text
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let names = input["actions"].as_string_vec();
    // payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
    let payoff: Payoff = input["payoff"].as_array().iter().map(|row| row.as_i64_vec()).collect();
    let n = names.len();
    let learns = input["opponent"].is_null(); // player 2 learns too; otherwise it plays a fixed mix
    let learners = if learns { 2 } else { 1 };
    let mut weights = Vec::new();
    let mut fixed = Vec::new();
    if !learns {
        weights = input["opponent"].as_i64_vec();
        let total: i64 = weights.iter().sum();
        for &w in &weights {
            fixed.push(w as f64 / total as f64);
        }
    }
    let mut players: Vec<Learner> = (0..learners).map(|_| Learner::new(n)).collect();
    let mut board = Board::new(t, &names, learners);
    t.legend("done", "Best reply");
    t.legend("target", "Played this round");

    if learns {
        let target = equilibrium(&payoff);
        let mut same = true;
        for a in 1..target.len() {
            if (target[a] - target[0]).abs() > 1e-9 {
                same = false;
            }
        }
        if !target.is_empty() && same {
            board.chart.reference("equilibrium, every action", target[0]);
        } else {
            for (a, &share) in target.iter().enumerate() {
                board.chart.reference(&format!("{} at equilibrium", names[a]), share);
            }
        }
        t.note("Both players start with no regrets and play uniformly at random");
    } else {
        t.note(format!("Player 2 does not learn: it always plays {}", mix_text(&names, &fixed)));
    }

    let rounds = input["rounds"].as_i64();
    let detail = input["detail"].as_i64();
    let every = input["every"].as_i64();
    let board_every = input["board_every"].as_i64();
    for r in 1..=rounds {
        let strategies: Vec<Vec<f64>> = players.iter().map(|player| player.strategy()).collect();
        let first = players[0].choose(&mut prng);
        let second = if learns { players[1].choose(&mut prng) } else { fixed_choice(&mut prng, &weights) };
        let (f, s) = (first, second);
        // Regret of each action: what it would have won against what the other player did, minus what was won.
        for a in 0..n {
            players[0].regrets[a] += payoff[a][s] - payoff[f][s];
        }
        if learns {
            for b in 0..n {
                players[1].regrets[b] += payoff[f][s] - payoff[f][b];
            }
        }
        for (p, player) in players.iter_mut().enumerate() {
            for a in 0..n {
                player.strategy_sum[a] += strategies[p][a];
            }
        }
        if r <= detail {
            t.note(format!(
                "Round {}: player 1 plays {}, player 2 plays {}; player 1 wins {}",
                r, names[f], names[s], payoff[f][s]
            ));
            board.table.mark(0, first, "target");
            board.table.mark(2, second, "target");
            board.show(&players, &fixed, r);
            board.table.mark(0, first, "idle");
            board.table.mark(2, second, "idle");
        } else if r % board_every == 0 || r == rounds {
            board.show(&players, &fixed, r);
        } else if r % every == 0 {
            board.plot(&players, r);
        }
        if r == detail {
            t.note(format!(
                "From here on the chart gets a point every {every} rounds, and the regrets and table are shown every \
                 {board_every}"
            ));
        }
    }

    let average = players[0].average(rounds);
    if !learns {
        let mut best = 0;
        let mut best_value = 0.0;
        for a in 0..n {
            let mut value = 0.0;
            for b in 0..n {
                value += fixed[b] * payoff[a][b] as f64;
            }
            if a == 0 || value > best_value {
                best = a;
                best_value = value;
            }
        }
        board.table.mark(1, best, "done");
        t.note(format!(
            "Against this fixed mix the best reply is {}; regret matching plays it {}% of the time on average, and the \
             regrets of the other actions keep falling",
            names[best],
            percent(average[best])
        ));
    } else {
        let shares = mix_text(&names, &average);
        let balance = equilibrium(&payoff);
        let mut gap = 0;
        for a in 0..balance.len() {
            let off = percent(average[a]) - percent(balance[a]);
            gap = gap.max(off.abs());
        }
        if !balance.is_empty() && gap <= 5 {
            t.note(format!(
                "After {} rounds player 1's average strategy is {}; the equilibrium is {}. The strategy of the moment \
                 still swings from one action to another",
                rounds,
                shares,
                mix_text(&names, &balance)
            ));
        } else {
            t.note(format!(
                "After {rounds} rounds player 1's average strategy is {shares}; the strategy of the moment still \
                 swings from one action to another"
            ));
        }
    }
}
