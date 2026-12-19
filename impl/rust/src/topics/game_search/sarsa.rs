//! SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.

use algoviz::prelude::*;

// The four moves, in the order of the table's columns.
const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];
const STEP_REWARD: f64 = -1.0; // every move costs one
const CLIFF_REWARD: f64 = -100.0; // and stepping off the cliff a hundred, and back to the start

type Estimates = [f64; 4];

/// The move with the highest estimate, the first of them if several are equal.
fn best_of(estimates: &Estimates) -> usize {
    let mut best = 0;
    for mv in 1..4 {
        if estimates[mv] > estimates[best] {
            best = mv;
        }
    }
    best
}

/// An agent on a grid world with a cliff, and its estimate of every move in every cell.
///
/// Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
/// costs 100 and puts it back at the start. An episode ends at the goal.
struct Sarsa<'a> {
    world: &'a mut TracedGrid,
    start: usize,
    goal: usize,
    cliff: Vec<bool>,
    discount: f64,
    learning_rate: f64,
    epsilon: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    q: Vec<Estimates>,
    row_of: Vec<Option<usize>>,
    table: TracedGrid,
}

impl<'a> Sarsa<'a> {
    #[allow(clippy::too_many_arguments)]
    fn new(
        world: &'a mut TracedGrid,
        start: usize,
        goal: usize,
        cliff: Vec<bool>,
        discount: f64,
        learning_rate: f64,
        epsilon: f64,
        prng: &'a mut Prng,
        t: &'a Tracer,
    ) -> Sarsa<'a> {
        let size = world.size();
        let mut row_of = vec![None; size];
        let labels = choices(world, goal, &cliff, &mut row_of);
        let table = t.table("q", &labels, &ARROWS);
        let agent = Sarsa {
            world,
            start,
            goal,
            cliff,
            discount,
            learning_rate,
            epsilon,
            prng,
            t,
            q: vec![[0.0; 4]; size],
            row_of,
            table,
        };
        for cell in 0..agent.world.size() {
            if agent.cliff[cell] {
                agent.world.set_cell(cell, -100);
                agent.world.mark_cell(cell, "rejected");
            }
        }
        agent.world.mark_cell(agent.goal, "target");
        agent
    }

    /// Run the episodes. The first `shown_steps` moves are shown one by one, the rest only by what they changed.
    ///
    /// The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
    /// chart shows the average reward of every ten episodes.
    fn learn(&mut self, episodes: i64, max_steps: i64, shown_steps: i64) {
        let chart = self.t.plot("reward", &["reward"], "episode", "reward per episode");
        let mut shown = self.q.clone();
        let mut next_report = 1;
        let mut total = 0.0;
        self.t.set("episode", 1);
        for episode in 1..=episodes {
            total += self.run_episode(max_steps, shown_steps);
            self.t.resume();
            if episode % 10 == 0 {
                chart.add("reward", episode, total / 10.0);
                total = 0.0;
            }
            if episode == next_report || episode == episodes {
                self.t.set("episode", episode);
                self.show_changes(&shown);
                shown = self.q.clone();
                if episode == 1 {
                    self.t
                        .note("From here on the tables are brought up to date after episodes 8 and 64 and at the end");
                }
                next_report *= 8;
            }
            self.t.pause(); // the next episode runs, but its steps are not recorded
        }
        self.t.resume();
    }

    /// Follow the best known move from the start until the goal. Returns the cells passed through.
    fn greedy_path(&mut self) -> Vec<usize> {
        let mut path = vec![self.start];
        let mut on_path = vec![false; self.world.size()];
        let mut cell = self.start;
        while cell != self.goal {
            on_path[cell] = true;
            self.world.mark_cell(cell, "path");
            let mv = best_of(&self.q[cell]);
            self.table.mark(self.row_of[cell].unwrap(), mv, "path");
            cell = self.after(cell, mv);
            if self.cliff[cell] {
                self.t.note("The best known moves from the start lead over the cliff: not enough has been learned yet");
                return path;
            }
            if on_path[cell] {
                self.t
                    .note("The best known moves from the start go round in a circle: not enough has been learned yet");
                return path;
            }
            path.push(cell);
        }
        self.t.note(format!("The best known moves from the start reach the goal in {} steps", path.len() - 1));
        path
    }

    /// The cell a move leads to: the same cell when the edge is in the way.
    fn after(&self, cell: usize, mv: usize) -> usize {
        let r = self.world.row(cell) as i64 + ROW_STEP[mv];
        let c = self.world.col(cell) as i64 + COL_STEP[mv];
        if r < 0 || r >= self.world.rows() as i64 || c < 0 || c >= self.world.cols() as i64 {
            return cell;
        }
        self.world.cell(r, c)
    }

    /// Epsilon-greedy: mostly the best move known so far, but now and then a random one.
    fn choose(&mut self, cell: usize) -> usize {
        if self.prng.next_double() < self.epsilon {
            self.t.note("A random move this time, to explore");
            return self.prng.next_int(4usize);
        }
        best_of(&self.q[cell])
    }

    /// Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
    ///
    /// Only the first `shown_steps` moves are recorded.
    fn run_episode(&mut self, max_steps: i64, shown_steps: i64) -> f64 {
        let mut cell = self.start;
        self.world.mark_cell(cell, "active");
        let mut mv = self.choose(cell);
        let mut total = 0.0;
        let mut steps = 0;
        while cell != self.goal && steps < max_steps {
            if steps == shown_steps {
                self.world.mark_cell(cell, "idle");
                self.t.note("The rest of this episode runs without being shown");
                self.t.pause();
            }
            let row = self.row_of[cell].unwrap();
            self.table.mark(row, mv, "active");
            let mut arrived = self.after(cell, mv);
            let mut reward = STEP_REWARD;
            if self.cliff[arrived] {
                reward = CLIFF_REWARD;
                self.t.note("Over the edge of the cliff: -100, and back to the start");
                arrived = self.start;
            }
            total += reward;
            steps += 1;
            if arrived != cell {
                self.world.mark_cell(cell, "idle");
                if arrived != self.goal {
                    self.world.mark_cell(arrived, "active");
                }
            }

            // The next move is chosen now, by the same exploring rule, and the update looks at it:
            // state, action, reward, state, action.
            let mut following = 0;
            let mut ahead = 0.0;
            if arrived != self.goal {
                following = self.choose(arrived);
                ahead = self.q[arrived][following];
            }
            let target = reward + self.discount * ahead;
            let before = self.q[cell][best_of(&self.q[cell])];
            self.q[cell][mv] += self.learning_rate * (target - self.q[cell][mv]);
            self.table.set_real(row, mv, self.q[cell][mv]);
            if self.q[cell][best_of(&self.q[cell])] != before {
                let (r, c) = (self.world.row(cell), self.world.col(cell));
                self.world.set_real(r, c, self.q[cell][best_of(&self.q[cell])]);
            }
            self.table.mark(row, mv, "idle");
            cell = arrived;
            mv = following;
        }
        if cell != self.goal {
            self.world.mark_cell(cell, "idle");
        }
        total
    }

    /// Bring both tables up to date, given the estimates they showed last.
    fn show_changes(&mut self, shown: &[Estimates]) {
        for cell in 0..self.world.size() {
            let Some(row) = self.row_of[cell] else {
                continue;
            };
            for mv in 0..4 {
                if self.q[cell][mv] != shown[cell][mv] {
                    self.table.set_real(row, mv, self.q[cell][mv]);
                }
            }
            let worth = self.q[cell][best_of(&self.q[cell])];
            if worth != shown[cell][best_of(&shown[cell])] {
                let (r, c) = (self.world.row(cell), self.world.col(cell));
                self.world.set_real(r, c, worth);
            }
        }
    }
}

/// The table has a row for every cell in which the agent has a choice to make.
fn choices(world: &TracedGrid, goal: usize, cliff: &[bool], row_of: &mut [Option<usize>]) -> Vec<String> {
    let mut labels = Vec::new();
    for cell in 0..world.size() {
        if cell != goal && !cliff[cell] {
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
    let mut world = t.grid("world", &input["world"]);
    let mut cliff = vec![false; world.size()];
    for place in input["cliff"].as_array() {
        cliff[cell_at(&world, place)] = true;
    }
    let mut prng = Prng::new(input["seed"].as_u64());
    let start = cell_at(&world, &input["start"]);
    let goal = cell_at(&world, &input["goal"]);
    let mut agent = Sarsa::new(
        &mut world,
        start,
        goal,
        cliff,
        input["discount"].as_f64(),
        input["learning_rate"].as_f64(),
        input["epsilon"].as_f64(),
        &mut prng,
        t,
    );
    agent.learn(input["episodes"].as_i64(), input["max_steps"].as_i64(), input["shown_steps"].as_i64());
    agent.greedy_path();
}
