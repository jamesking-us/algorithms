//! Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.

use algoviz::prelude::*;

/// The four moves, in the order of the table's columns.
const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

type Estimates = [f64; 4];

/// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
fn hundredths(value: f64) -> i64 {
    if value < 0.0 {
        return -((-value * 100.0 + 0.5) as i64);
    }
    (value * 100.0 + 0.5) as i64
}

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

/// The world's exits and rewards, and how the agent learns.
struct Settings {
    start: usize,
    goal: usize,
    pit: usize,
    step_reward: f64,
    discount: f64,
    learning_rate: f64,
    epsilon: f64,
}

/// An agent in a grid world, and its estimate of every move in every cell.
///
/// Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
/// move earns the step reward and always succeeds, except that a move into a wall or off the
/// grid leaves the agent where it is.
struct QLearning<'a> {
    world: &'a mut TracedGrid,
    start: usize,
    goal: usize,
    pit: usize,
    step_reward: f64,
    discount: f64,
    learning_rate: f64,
    epsilon: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    q: Vec<Estimates>,
    tried: Vec<[bool; 4]>,
    row_of: Vec<Option<usize>>,
    table: TracedGrid,
}

impl<'a> QLearning<'a> {
    fn new(world: &'a mut TracedGrid, settings: Settings, prng: &'a mut Prng, t: &'a Tracer) -> Self {
        let size = world.size();
        let mut row_of = vec![None; size];
        let labels = choices(world, settings.goal, settings.pit, &mut row_of);
        let table = t.table("q", &labels, &ARROWS);
        world.set_cell(settings.goal, 100);
        world.mark_cell(settings.goal, "target");
        world.set_cell(settings.pit, -100);
        world.mark_cell(settings.pit, "rejected");
        QLearning {
            world,
            start: settings.start,
            goal: settings.goal,
            pit: settings.pit,
            step_reward: settings.step_reward,
            discount: settings.discount,
            learning_rate: settings.learning_rate,
            epsilon: settings.epsilon,
            prng,
            t,
            q: vec![[0.0; 4]; size],
            tried: vec![[false; 4]; size],
            row_of,
            table,
        }
    }

    /// Run the episodes. The first is shown move by move, the rest only by what they changed.
    ///
    /// The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
    /// The chart shows the average length of the episodes since the previous point.
    fn learn(&mut self, episodes: i64, max_steps: i64) {
        let chart = self.t.plot("length", &["steps"], "episode", "steps per episode");
        let mut shown = self.q.clone();
        let mut shown_tried = self.tried.clone();
        let mut next_report = 1;
        let mut steps = 0;
        let mut since = 0;
        self.t.set("episode", 1);
        for episode in 1..=episodes {
            steps += self.run_episode(max_steps);
            since += 1;
            if episode != next_report && episode != episodes {
                continue;
            }
            if episode > 1 {
                self.t.resume();
                self.t.set("episode", episode);
                self.show_changes(&shown, &shown_tried);
            }
            chart.add("steps", episode, steps as f64 / since as f64);
            if episode == episodes {
                break;
            }
            if episode == 1 {
                self.t.note(
                    "Later episodes repeat exactly these steps. From here on the tables are \
                     brought up to date after episodes 2, 4, 8 and so on",
                );
            }
            shown = self.q.clone();
            shown_tried = self.tried.clone();
            next_report *= 2;
            steps = 0;
            since = 0;
            self.t.pause(); // the episodes up to the next report run, but their steps are not recorded
        }
    }

    /// Follow the best known move from the start until an exit. Returns the cells passed through.
    fn greedy_path(&mut self) -> Vec<usize> {
        let mut path = vec![self.start];
        let mut on_path = vec![false; self.world.size()];
        let mut cell = self.start;
        while cell != self.goal && cell != self.pit {
            on_path[cell] = true;
            self.world.mark_cell(cell, "path");
            let mv = best_of(&self.q[cell]);
            self.table.mark(self.row(cell), mv, "path");
            cell = self.after(cell, mv);
            if on_path[cell] {
                self.t.note("The best known moves from the start never reach an exit: not enough has been learned yet");
                return path;
            }
            path.push(cell);
        }
        let steps = (path.len() - 1).to_string();
        if cell == self.goal {
            self.t.note(format!("The best known moves from the start reach the goal in {steps} steps"));
        } else {
            self.t.note(format!("The best known moves from the start end in the pit after {steps} steps"));
        }
        path
    }

    /// The table row of a cell in which the agent has a choice to make.
    fn row(&self, cell: usize) -> usize {
        self.row_of[cell].expect("the cell has a row in the table")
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

    /// What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move.
    fn worth(&self, cell: usize) -> f64 {
        if cell == self.goal {
            return 1.0;
        }
        if cell == self.pit {
            return -1.0;
        }
        self.q[cell][best_of(&self.q[cell])]
    }

    /// Mostly the best move known so far, but now and then a random one, so that every move gets tried.
    fn choose(&mut self, cell: usize) -> usize {
        if self.prng.next_double() < self.epsilon {
            self.t.note("A random move this time, to explore");
            return self.prng.next_int(4usize);
        }
        best_of(&self.q[cell])
    }

    /// Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken.
    fn run_episode(&mut self, max_steps: i64) -> i64 {
        let mut cell = self.start;
        self.world.mark_cell(cell, "active");
        let mut steps = 0;
        while cell != self.goal && cell != self.pit && steps < max_steps {
            let mv = self.choose(cell);
            self.table.mark(self.row(cell), mv, "active");
            let arrived = self.after(cell, mv);
            if arrived != cell {
                self.world.mark_cell(cell, "idle");
                if arrived != self.goal && arrived != self.pit {
                    self.world.mark_cell(arrived, "active");
                }
            }
            steps += 1;

            // What the move turned out to be worth: its reward, and the discounted worth of where it led.
            let target = self.step_reward + self.discount * self.worth(arrived);
            self.t.set("target", hundredths(target));
            let before = hundredths(self.worth(cell));
            // Move the estimate part of the way from what it was towards the target.
            self.q[cell][mv] += self.learning_rate * (target - self.q[cell][mv]);
            self.tried[cell][mv] = true;
            let row = self.row(cell);
            self.table.set(row, mv, hundredths(self.q[cell][mv]));
            if hundredths(self.worth(cell)) != before {
                self.world.set_cell(cell, hundredths(self.worth(cell)));
            }
            self.table.mark(row, mv, "idle");
            cell = arrived;
        }
        if cell != self.goal && cell != self.pit {
            self.world.mark_cell(cell, "idle");
        }
        self.t.set("target", Json::Null);
        steps
    }

    /// Bring both tables up to date, given the estimates they showed last.
    fn show_changes(&mut self, shown: &[Estimates], shown_tried: &[[bool; 4]]) {
        for cell in 0..self.world.size() {
            let Some(row) = self.row_of[cell] else {
                continue;
            };
            for mv in 0..4 {
                let changed = hundredths(self.q[cell][mv]) != hundredths(shown[cell][mv]);
                if self.tried[cell][mv] && (changed || !shown_tried[cell][mv]) {
                    self.table.set(row, mv, hundredths(self.q[cell][mv]));
                }
            }
            if hundredths(self.worth(cell)) != hundredths(shown[cell][best_of(&shown[cell])]) {
                self.world.set_cell(cell, hundredths(self.worth(cell)));
            }
        }
    }
}

/// The table has a row for every cell in which the agent has a choice to make.
fn choices(world: &TracedGrid, goal: usize, pit: usize, row_of: &mut [Option<usize>]) -> Vec<String> {
    let mut labels = Vec::new();
    for cell in 0..world.size() {
        if cell != goal && cell != pit && !world.is_wall(world.row(cell), world.col(cell)) {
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
    let mut prng = Prng::new(input["seed"].as_u64());
    let settings = Settings {
        start: cell_at(&world, &input["start"]),
        goal: cell_at(&world, &input["goal"]),
        pit: cell_at(&world, &input["pit"]),
        step_reward: input["step_reward"].as_f64(),
        discount: input["discount"].as_f64(),
        learning_rate: input["learning_rate"].as_f64(),
        epsilon: input["epsilon"].as_f64(),
    };
    let mut agent = QLearning::new(&mut world, settings, &mut prng, t);
    agent.learn(input["episodes"].as_i64(), input["max_steps"].as_i64());
    agent.greedy_path();
}
