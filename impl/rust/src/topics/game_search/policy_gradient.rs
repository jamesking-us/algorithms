//! Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
//! probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
//! preference of every move made up or down in proportion to the return that followed it.

use algoviz::prelude::*;

// The four moves, in the order of the table's columns.
const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

type Moves = [f64; 4];

/// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
fn softmax(preferences: &Moves) -> Moves {
    let mut top = preferences[0];
    for &value in preferences {
        if value > top {
            top = value;
        }
    }
    let mut weights = [0.0; 4];
    let mut total = 0.0;
    for mv in 0..4 {
        weights[mv] = fmath::exp(preferences[mv] - top);
        total += weights[mv];
    }
    for weight in weights.iter_mut() {
        *weight /= total;
    }
    weights
}

/// The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
fn sample(probabilities: &Moves, u: f64) -> usize {
    let mut edge = 0.0;
    for (mv, &probability) in probabilities.iter().enumerate().take(3) {
        edge += probability;
        if u < edge {
            return mv;
        }
    }
    3
}

/// The return after each step: its reward plus the discounted return of the rest of the episode.
fn returns_of(rewards: &[f64], discount: f64) -> Vec<f64> {
    let mut result = vec![0.0; rewards.len()];
    let mut after = 0.0;
    for step in (0..rewards.len()).rev() {
        after = rewards[step] + discount * after;
        result[step] = after;
    }
    result
}

/// A probability as a whole number of percent, rounded to the nearest.
fn percent(probability: f64) -> i64 {
    (probability * 100.0 + 0.5) as i64
}

/// A value rounded to two decimal places, for showing.
fn two_places(value: f64) -> f64 {
    if value < 0.0 {
        return -((-value * 100.0 + 0.5) as i64) as f64 / 100.0;
    }
    ((value * 100.0 + 0.5) as i64) as f64 / 100.0
}

/// The position of the largest value, the first of them if several are equal.
fn best_of(values: &Moves) -> usize {
    let mut best = 0;
    for mv in 1..4 {
        if values[mv] > values[best] {
            best = mv;
        }
    }
    best
}

/// One walk through the world: the cells stood in, the moves made there and the rewards they earned.
#[derive(Default)]
struct Episode {
    cells: Vec<usize>,
    moves: Vec<usize>,
    rewards: Vec<f64>,
}

/// An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
///
/// Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
/// reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
struct Reinforce<'a> {
    world: &'a mut TracedGrid,
    start: usize,
    goal: usize,
    step_reward: f64,
    goal_reward: f64,
    discount: f64,
    learning_rate: f64,
    use_baseline: bool,
    prng: &'a mut Prng,
    t: &'a Tracer,
    preference: Vec<Moves>,
    baseline: f64, // the average of the returns seen in earlier episodes
    seen: i64,     // how many returns that average is over
    row_of: Vec<Option<usize>>,
    table: TracedGrid,
    shown: Vec<[i64; 4]>, // the percentages the table shows
    shown_arrow: Vec<Option<usize>>,
}

impl<'a> Reinforce<'a> {
    #[allow(clippy::too_many_arguments)]
    fn new(
        world: &'a mut TracedGrid,
        start: usize,
        goal: usize,
        step_reward: f64,
        goal_reward: f64,
        discount: f64,
        learning_rate: f64,
        use_baseline: bool,
        prng: &'a mut Prng,
        t: &'a Tracer,
    ) -> Reinforce<'a> {
        let size = world.size();
        let mut row_of = vec![None; size];
        let labels = choices(world, goal, &mut row_of);
        let table = t.table("policy", &labels, &ARROWS);
        world.mark_cell(goal, "target");
        Reinforce {
            world,
            start,
            goal,
            step_reward,
            goal_reward,
            discount,
            learning_rate,
            use_baseline,
            prng,
            t,
            preference: vec![[0.0; 4]; size],
            baseline: 0.0,
            seen: 0,
            row_of,
            table,
            shown: vec![[-1; 4]; size],
            shown_arrow: vec![None; size],
        }
    }

    /// Run the episodes. The first is shown move by move; after that the table is brought up to date after
    /// episodes 4, 16, 64 and so on, and the chart gets the average return of every `chart_every` episodes.
    fn train(&mut self, episodes: i64, max_steps: usize, chart_every: i64) {
        let chart = self.t.plot("return", &["average return"], "episode", "return per episode");
        self.show();
        let mut next_report = 1;
        let mut total = 0.0;
        self.t.set("episode", 1);
        for episode in 1..=episodes {
            let walked = self.run_episode(max_steps);
            for &reward in &walked.rewards {
                total += reward;
            }
            if episode == 1 {
                self.t.note(format!(
                    "The episode ended after {} moves. Now every move made is pushed up or down by the return that \
                     followed it",
                    walked.moves.len()
                ));
            }
            self.learn_from(&walked);
            self.t.resume(); // if it was paused: what follows is recorded
            if episode % chart_every == 0 {
                chart.add("average return", episode, total / chart_every as f64);
                total = 0.0;
            }
            if episode == next_report || episode == episodes {
                self.t.set("episode", episode);
                if self.use_baseline {
                    self.t.set("baseline", two_places(self.baseline));
                }
                self.show();
                if episode == 1 && episodes > 1 {
                    self.t.note(
                        "Later episodes repeat exactly this. From here on the table is brought up to date after \
                         episodes 4, 16, 64 and so on",
                    );
                }
                next_report *= 4;
            }
            if episode < episodes {
                self.t.pause(); // the next episode runs, but its moves are not recorded
            }
        }
    }

    /// Follow the likeliest move from the start until the goal. Returns the cells passed through.
    fn likeliest_path(&mut self) -> Vec<usize> {
        let mut path = vec![self.start];
        let mut on_path = vec![false; self.world.size()];
        let mut cell = self.start;
        while cell != self.goal {
            on_path[cell] = true;
            self.world.mark_cell(cell, "path");
            let mv = best_of(&softmax(&self.preference[cell]));
            self.table.mark(self.row_of[cell].unwrap(), mv, "path");
            cell = self.after(cell, mv);
            if on_path[cell] {
                self.t.note("The likeliest moves from the start never reach the goal");
                return path;
            }
            path.push(cell);
        }
        self.t.note(format!("The likeliest moves from the start reach the goal in {} steps", path.len() - 1));
        path
    }

    /// The cell a move leads to: the same cell when a wall or the edge is in the way.
    fn after(&self, cell: usize, mv: usize) -> usize {
        let r = self.world.row(cell) as i64 + ROW_STEP[mv];
        let c = self.world.col(cell) as i64 + COL_STEP[mv];
        if r < 0 || r >= self.world.rows() as i64 || c < 0 || c >= self.world.cols() as i64 || self.world.is_wall(r, c)
        {
            return cell;
        }
        self.world.cell(r, c)
    }

    /// Walk from the start, sampling every move from the policy, until the goal or the step limit.
    fn run_episode(&mut self, max_steps: usize) -> Episode {
        let mut walked = Episode::default();
        let mut cell = self.start;
        self.world.mark_cell(cell, "active");
        while cell != self.goal && walked.moves.len() < max_steps {
            let mv = sample(&softmax(&self.preference[cell]), self.prng.next_double());
            let arrived = self.after(cell, mv);
            walked.cells.push(cell);
            walked.moves.push(mv);
            walked.rewards.push(self.step_reward + if arrived == self.goal { self.goal_reward } else { 0.0 });
            if arrived != cell {
                self.world.mark_cell(cell, "idle");
                self.world.mark_cell(arrived, "active");
            }
            cell = arrived;
        }
        self.world.mark_cell(cell, if cell == self.goal { "target" } else { "idle" });
        walked
    }

    /// The REINFORCE update. For every step of the episode, move the preferences of its cell along the
    /// gradient of log(probability of the move made), scaled by the return that followed, less the baseline.
    fn learn_from(&mut self, walked: &Episode) {
        let returns = returns_of(&walked.rewards, self.discount);
        let baseline = if self.use_baseline { self.baseline } else { 0.0 };
        for step in 0..walked.moves.len() {
            let cell = walked.cells[step];
            let probabilities = softmax(&self.preference[cell]);
            let signal = returns[step] - baseline;
            for mv in 0..4 {
                // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
                let gradient = (if mv == walked.moves[step] { 1.0 } else { 0.0 }) - probabilities[mv];
                self.preference[cell][mv] += self.learning_rate * signal * gradient;
            }
        }
        for &value in &returns {
            self.seen += 1;
            self.baseline += (value - self.baseline) / self.seen as f64;
        }
    }

    /// Bring the table of probabilities and the arrows on the grid up to date.
    fn show(&mut self) {
        for cell in 0..self.world.size() {
            let Some(row) = self.row_of[cell] else {
                continue;
            };
            let probabilities = softmax(&self.preference[cell]);
            for mv in 0..4 {
                if percent(probabilities[mv]) != self.shown[cell][mv] {
                    self.shown[cell][mv] = percent(probabilities[mv]);
                    self.table.set(row, mv, self.shown[cell][mv]);
                }
            }
            let likeliest = best_of(&probabilities);
            if self.shown_arrow[cell] != Some(likeliest) {
                self.shown_arrow[cell] = Some(likeliest);
                let (r, c) = (self.world.row(cell), self.world.col(cell));
                self.world.set_text(r, c, ARROWS[likeliest]);
            }
        }
    }
}

/// The table has a row for every cell in which the agent has a choice to make.
fn choices(world: &TracedGrid, goal: usize, row_of: &mut [Option<usize>]) -> Vec<String> {
    let mut labels = Vec::new();
    for cell in 0..world.size() {
        if cell != goal && !world.is_wall(world.row(cell), world.col(cell)) {
            row_of[cell] = Some(labels.len());
            labels.push(format!("{},{}", world.row(cell), world.col(cell)));
        }
    }
    labels
}

fn cell_at(world: &TracedGrid, position: &Json) -> usize {
    world.cell(position[0].as_i64(), position[1].as_i64())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Agent");
    t.legend("target", "Goal");
    t.legend("path", "Likeliest moves");
    let mut world = t.grid("world", &input["world"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    let start = cell_at(&world, &input["start"]);
    let goal = cell_at(&world, &input["goal"]);
    let mut agent = Reinforce::new(
        &mut world,
        start,
        goal,
        input["step_reward"].as_f64(),
        input["goal_reward"].as_f64(),
        input["discount"].as_f64(),
        input["learning_rate"].as_f64(),
        input["baseline"].as_bool(),
        &mut prng,
        t,
    );
    agent.train(input["episodes"].as_i64(), input["max_steps"].as_usize(), input["chart_every"].as_i64());
    agent.likeliest_path();
}
