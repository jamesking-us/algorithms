//! One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
//! together. After every single move the critic compares what it expected with the reward received plus what
//! it expects from the next state; that difference, the temporal-difference error, corrects the critic and
//! tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
//! episode and uses the whole return, is included for comparison.

use algoviz::prelude::*;

const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"]; // the four moves, in the order of the preferences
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

/// A value rounded to two decimal places, for showing.
fn two_places(value: f64) -> f64 {
    if value < 0.0 {
        return -((-value * 100.0 + 0.5) as i64) as f64 / 100.0;
    }
    ((value * 100.0 + 0.5) as i64) as f64 / 100.0
}

/// An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
/// reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
///
/// The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
/// The critic is a table with one number per cell: the return it expects from there on.
struct Agent {
    start: usize,
    goal: usize,
    preference: Vec<Moves>,
    value: Vec<f64>, // the critic; the goal's entry stays 0
    rows: i64,       // the world's shape and walls
    cols: i64,
    wall: Vec<bool>,
    step_reward: f64,
    discount: f64,
    actor_rate: f64,
    critic_rate: f64,
    prng: Prng,
}

impl Agent {
    #[allow(clippy::too_many_arguments)]
    fn new(
        world: &TracedGrid,
        start: usize,
        goal: usize,
        step_reward: f64,
        discount: f64,
        actor_rate: f64,
        critic_rate: f64,
        seed: u64,
    ) -> Agent {
        let wall = (0..world.size()).map(|cell| world.is_wall(world.row(cell), world.col(cell))).collect();
        Agent {
            start,
            goal,
            preference: vec![[0.0; 4]; world.size()],
            value: vec![0.0; world.size()],
            rows: world.rows() as i64,
            cols: world.cols() as i64,
            wall,
            step_reward,
            discount,
            actor_rate,
            critic_rate,
            prng: Prng::new(seed),
        }
    }

    /// The cell a move leads to: the same cell when a wall or the edge is in the way.
    fn after(&self, cell: usize, mv: usize) -> usize {
        let r = cell as i64 / self.cols + ROW_STEP[mv];
        let c = cell as i64 % self.cols + COL_STEP[mv];
        if r < 0 || r >= self.rows || c < 0 || c >= self.cols || self.wall[(r * self.cols + c) as usize] {
            return cell;
        }
        (r * self.cols + c) as usize
    }

    /// Move the preferences of a cell along the gradient of log(probability of the move made),
    /// scaled by a signal that says how good the move turned out to be.
    fn reinforce(&mut self, cell: usize, mv: usize, signal: f64) {
        let actor_rate = self.actor_rate;
        let preferences = &mut self.preference[cell];
        let probabilities = softmax(preferences);
        for other in 0..4 {
            // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
            let gradient = (if other == mv { 1.0 } else { 0.0 }) - probabilities[other];
            preferences[other] += actor_rate * signal * gradient;
        }
    }

    /// One episode in which both tables are updated after every move. Returns the episode's return.
    fn actor_critic_episode(&mut self, max_steps: i64, mut watcher: Option<&mut Display>) -> f64 {
        let mut cell = self.start;
        let mut total = 0.0;
        let mut steps = 0;
        while cell != self.goal && steps < max_steps {
            let probabilities = softmax(&self.preference[cell]);
            let u = self.prng.next_double();
            let mv = sample(&probabilities, u);
            let arrived = self.after(cell, mv);
            // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
            let error = self.step_reward + self.discount * self.value[arrived] - self.value[cell];
            self.value[cell] += self.critic_rate * error;
            self.reinforce(cell, mv, error);
            total += self.step_reward;
            steps += 1;
            if let Some(watcher) = watcher.as_deref_mut() {
                watcher.moved(self, cell, arrived, error);
            }
            cell = arrived;
        }
        total
    }

    /// One episode of REINFORCE: walk to the end first, then update every move made by the return
    /// that followed it. Returns the episode's return.
    fn reinforce_episode(&mut self, max_steps: usize, mut watcher: Option<&mut Display>) -> f64 {
        let mut cells = Vec::new();
        let mut moves = Vec::new();
        let mut cell = self.start;
        while cell != self.goal && moves.len() < max_steps {
            let probabilities = softmax(&self.preference[cell]);
            let u = self.prng.next_double();
            let mv = sample(&probabilities, u);
            let arrived = self.after(cell, mv);
            cells.push(cell);
            moves.push(mv);
            if let Some(watcher) = watcher.as_deref_mut() {
                watcher.moved(self, cell, arrived, 0.0);
            }
            cell = arrived;
        }
        let mut after_step = 0.0;
        let mut returns = vec![0.0; moves.len()];
        for step in (0..moves.len()).rev() {
            after_step = self.step_reward + self.discount * after_step;
            returns[step] = after_step;
        }
        for step in 0..moves.len() {
            self.reinforce(cells[step], moves[step], returns[step]);
        }
        self.step_reward * moves.len() as f64
    }
}

/// The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values.
struct Display<'a> {
    world: &'a mut TracedGrid,
    critic: Option<&'a mut TracedGrid>,
    t: &'a Tracer,
    arrow: Vec<Option<usize>>,
    at: usize, // where the agent is in the episode that is shown in full
}

impl<'a> Display<'a> {
    fn new(agent: &Agent, world: &'a mut TracedGrid, critic: Option<&'a mut TracedGrid>, t: &'a Tracer) -> Display<'a> {
        let size = world.size();
        Display { world, critic, t, arrow: vec![None; size], at: agent.start }
    }

    /// One move of the episode that is shown in full: where the agent went and, for actor-critic,
    /// the error the critic found and the value it corrected.
    fn moved(&mut self, agent: &Agent, cell: usize, arrived: usize, error: f64) {
        if let Some(critic) = self.critic.as_deref_mut() {
            self.t.set("TD error", two_places(error));
            critic.set_real(self.world.row(cell), self.world.col(cell), two_places(agent.value[cell]));
        }
        if arrived != cell {
            self.world.mark_cell(cell, "idle");
            self.world.mark_cell(arrived, if arrived == agent.goal { "target" } else { "active" });
            self.at = arrived;
        }
    }

    /// Take the agent off the grid when the episode shown in full is over.
    fn clear_walk(&mut self, agent: &Agent) {
        if self.at != agent.goal {
            self.world.mark_cell(self.at, "idle");
        }
        if self.critic.is_some() {
            self.t.set("TD error", Json::Null);
        }
    }

    fn show(&mut self, agent: &Agent) {
        for cell in 0..self.world.size() {
            let r = self.world.row(cell);
            let c = self.world.col(cell);
            if self.world.is_wall(r, c) || cell == agent.goal {
                continue;
            }
            let likeliest = best_of(&softmax(&agent.preference[cell]));
            if self.arrow[cell] != Some(likeliest) {
                self.arrow[cell] = Some(likeliest);
                self.world.set_text(r, c, ARROWS[likeliest]);
            }
            if let Some(critic) = self.critic.as_deref_mut() {
                critic.set_real(r, c, two_places(agent.value[cell]));
            }
        }
    }
}

/// Run the episodes and chart the average return of every `chart_every` of them. With a display, the
/// first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
#[allow(clippy::too_many_arguments)]
fn train(
    agent: &mut Agent,
    method: &str,
    episodes: i64,
    max_steps: i64,
    chart_every: i64,
    chart: &TracedPlot,
    mut display: Option<&mut Display>,
    t: &Tracer,
) {
    let mut total = 0.0;
    let mut next_report = 1;
    if let Some(display) = display.as_deref_mut() {
        display.show(agent);
        t.set("episode", 1);
    }
    for episode in 1..=episodes {
        let mut watcher = if episode == 1 { display.as_deref_mut() } else { None };
        if let Some(watcher) = watcher.as_deref_mut() {
            watcher.world.mark_cell(agent.start, "active");
        }
        if method == "actor-critic" {
            total += agent.actor_critic_episode(max_steps, watcher);
        } else {
            total += agent.reinforce_episode(max_steps as usize, watcher);
        }
        if episode % chart_every == 0 {
            let average = total / chart_every as f64;
            chart.add(method, episode, average);
            total = 0.0;
        }
        if let Some(display) = display.as_deref_mut()
            && (episode == next_report || episode == episodes)
        {
            t.set("episode", episode);
            display.show(agent);
            if episode == 1 {
                display.clear_walk(agent);
            }
            if episode == 1 && episodes > 1 {
                t.note(
                    "Later episodes repeat exactly this. From here on the tables are brought up to date after \
                     episodes 4, 16, 64 and so on",
                );
            }
            next_report *= 4;
        }
    }
}

/// Follow the likeliest move from the start. Returns the number of steps to the goal, or None if
/// the moves go round in a circle.
fn likeliest_path(agent: &Agent, world: &TracedGrid, t: &Tracer) -> Option<i64> {
    let mut on_path = vec![false; world.size()];
    let mut cell = agent.start;
    let mut steps = 0;
    while cell != agent.goal {
        on_path[cell] = true;
        world.mark_cell(cell, "path");
        cell = agent.after(cell, best_of(&softmax(&agent.preference[cell])));
        if on_path[cell] {
            t.note("The likeliest moves from the start never reach the goal");
            return None;
        }
        steps += 1;
    }
    t.note(format!("The likeliest moves from the start reach the goal in {steps} steps"));
    Some(steps)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Agent");
    t.legend("target", "Goal");
    t.legend("path", "Likeliest moves");
    let methods = input["methods"].as_string_vec();
    let mut world = t.grid("policy", &input["world"]);
    let start = world.cell(input["start"][0].as_i64(), input["start"][1].as_i64());
    let goal = world.cell(input["goal"][0].as_i64(), input["goal"][1].as_i64());
    world.mark_cell(goal, "target");
    let mut critic: Option<TracedGrid> = None;
    if methods.last().unwrap() == "actor-critic" {
        let grid = critic.insert(t.grid("critic", &input["world"]));
        grid.mark_cell(goal, "target");
    }
    let chart = t.plot("return", &methods, "episode", "return per episode");
    for (k, method) in methods.iter().enumerate() {
        // Every method starts from the same seed. Only the last one listed is shown in the grids.
        let mut agent = Agent::new(
            &world,
            start,
            goal,
            input["step_reward"].as_f64(),
            input["discount"].as_f64(),
            input["actor_rate"].as_f64(),
            input["critic_rate"].as_f64(),
            input["seed"].as_u64(),
        );
        let last = k == methods.len() - 1;
        let mut display = Display::new(&agent, &mut world, critic.as_mut(), t);
        train(
            &mut agent,
            method,
            input["episodes"].as_i64(),
            input["max_steps"].as_i64(),
            input["chart_every"].as_i64(),
            &chart,
            if last { Some(&mut display) } else { None },
            t,
        );
        if last {
            likeliest_path(&agent, &world, t);
        }
    }
}
