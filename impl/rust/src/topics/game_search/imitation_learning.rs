//! Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
//! expert does in the states the expert visits and plays that back; a state the expert never showed gets a
//! default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
//! have done in every state the learner reached, adds those answers to the table and repeats.

use algoviz::prelude::*;

const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"]; // the four moves, in the order they are tried
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];
const DOWN: usize = 2;

/// A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
/// The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
/// of making its move. The expert's own demonstrations never slip.
struct World<'a> {
    grid: TracedGrid,
    start: usize,
    goal: usize,
    slip: f64,
    prng: &'a mut Prng,
    distance: Vec<i64>,
}

impl<'a> World<'a> {
    fn new(grid: TracedGrid, start: usize, goal: usize, slip: f64, prng: &'a mut Prng) -> World<'a> {
        let size = grid.size();
        let mut world = World { grid, start, goal, slip, prng, distance: vec![-1; size] };
        // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
        world.distance[goal] = 0;
        let mut queue = vec![goal];
        let mut head = 0;
        while head < queue.len() {
            // breadth-first search outwards from the goal
            let cell = queue[head];
            head += 1;
            for mv in 0..4 {
                let beside = world.after(cell, mv);
                if world.distance[beside] == -1 {
                    world.distance[beside] = world.distance[cell] + 1;
                    queue.push(beside);
                }
            }
        }
        world
    }

    /// The cell a move leads to: the same cell when a wall or the edge is in the way.
    fn after(&self, cell: usize, mv: usize) -> usize {
        let grid = &self.grid;
        let r = grid.row(cell) as i64 + ROW_STEP[mv];
        let c = grid.col(cell) as i64 + COL_STEP[mv];
        if r < 0 || r >= grid.rows() as i64 || c < 0 || c >= grid.cols() as i64 || grid.is_wall(r, c) {
            return cell;
        }
        grid.cell(r, c)
    }

    /// What the expert would do here: the first move that brings the goal one step closer.
    fn expert_move(&self, cell: usize) -> usize {
        for mv in 0..4 {
            if self.distance[self.after(cell, mv)] < self.distance[cell] {
                return mv;
            }
        }
        0 // only at the goal, or where the goal cannot be reached
    }

    /// The move actually made when the learner intends `move`: now and then it slides down instead.
    fn slipped(&mut self, mv: usize) -> usize {
        let u = self.prng.next_double();
        if u >= self.slip { mv } else { DOWN }
    }

    fn open(&self, cell: usize) -> bool {
        !self.grid.is_wall(self.grid.row(cell), self.grid.col(cell))
    }
}

/// A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
/// learner plays the default: the move that is the answer in the largest number of labelled cells.
struct Learner<'a, 'b> {
    world: &'a mut World<'b>,
    view: &'a mut TracedGrid,
    t: &'a Tracer,
    label: Vec<Option<usize>>, // the expert's move for each cell it has labelled
    queries: i64,              // how many times the expert has been asked
    default: usize,
    shown: Vec<Option<usize>>,
}

impl<'a, 'b> Learner<'a, 'b> {
    fn new(world: &'a mut World<'b>, view: &'a mut TracedGrid, t: &'a Tracer) -> Learner<'a, 'b> {
        let size = world.grid.size();
        Learner { world, view, t, label: vec![None; size], queries: 0, default: 0, shown: vec![None; size] }
    }

    fn move_at(&self, cell: usize) -> usize {
        self.label[cell].unwrap_or(self.default)
    }

    fn labelled(&self, cell: usize) -> bool {
        self.label[cell].is_some()
    }

    /// Add the expert's answer for one cell to the table.
    fn ask_expert(&mut self, cell: usize) {
        self.queries += 1;
        if !self.labelled(cell) {
            self.label[cell] = Some(self.world.expert_move(cell));
            self.view.mark_cell(cell, "done");
        }
    }

    /// Retrain: work out the default move again and bring the picture up to date.
    fn fit(&mut self) {
        let mut counts = [0; 4];
        for answer in self.label.iter().flatten() {
            counts[*answer] += 1;
        }
        self.default = 0;
        for candidate in 1..4 {
            if counts[candidate] > counts[self.default] {
                self.default = candidate;
            }
        }
        for cell in 0..self.world.grid.size() {
            if !self.world.open(cell) || cell == self.world.goal {
                continue;
            }
            if self.shown[cell] != Some(self.move_at(cell)) {
                self.shown[cell] = Some(self.move_at(cell));
                let grid = &self.world.grid;
                self.view.set_text(grid.row(cell), grid.col(cell), ARROWS[self.move_at(cell)]);
            }
        }
    }

    /// Behaviour cloning's data: the expert walks from the start to the goal and every cell it
    /// passes through is labelled with the move it made there.
    fn demonstrate(&mut self, max_steps: i64) {
        let mut cell = self.world.start;
        let mut steps = 0;
        while cell != self.world.goal && steps < max_steps {
            self.ask_expert(cell);
            cell = self.world.after(cell, self.world.expert_move(cell));
            steps += 1;
        }
    }

    /// One episode of the learner acting on its own table, with slips. Fills `visited` with the cells
    /// it stood in and returns whether it reached the goal.
    fn walk(&mut self, max_steps: usize, shown: bool, visited: &mut Vec<usize>) -> bool {
        let mut cell = self.world.start;
        visited.clear();
        if shown {
            self.view.mark_cell(cell, "active");
        }
        while cell != self.world.goal && visited.len() < max_steps {
            visited.push(cell);
            let made = self.world.slipped(self.move_at(cell));
            let arrived = self.world.after(cell, made);
            if shown && arrived != cell {
                self.view.mark_cell(cell, if self.labelled(cell) { "done" } else { "idle" });
                self.view.mark_cell(arrived, "active");
            }
            cell = arrived;
        }
        if shown {
            let state = if cell == self.world.goal {
                "target"
            } else if self.labelled(cell) {
                "done"
            } else {
                "idle"
            };
            self.view.mark_cell(cell, state);
        }
        cell == self.world.goal
    }

    /// The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move.
    fn success_rate(&mut self, trials: i64, max_steps: usize, shown: bool) -> i64 {
        let mut reached = 0;
        let mut visited = Vec::new();
        for trial in 0..trials {
            let success = self.walk(max_steps, shown && trial == 0, &mut visited);
            if trial == 0 && shown {
                self.t.note(format!(
                    "The learner's first test walk {}",
                    if success { "reaches the goal" } else { "never reaches the goal" }
                ));
            }
            reached += if success { 1 } else { 0 };
        }
        (100 * reached) / trials
    }
}

/// Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
/// expert labels where it went) or by cloning alone (the expert simply demonstrates again).
/// Returns the success rate after cloning and after every round.
#[allow(clippy::too_many_arguments)]
fn train(
    learner: &mut Learner,
    method: &str,
    demos: i64,
    rounds: i64,
    rollouts: i64,
    trials: i64,
    max_steps: i64,
    chart: &TracedPlot,
    t: &Tracer,
) -> Vec<i64> {
    for _ in 0..demos {
        learner.demonstrate(max_steps);
    }
    learner.fit();
    let mut rates = Vec::new();
    let mut visited = Vec::new();
    for round in 0..=rounds {
        if round > 0 {
            for _ in 0..rollouts {
                if method == "dagger" {
                    learner.walk(max_steps as usize, false, &mut visited);
                    for &cell in &visited {
                        learner.ask_expert(cell);
                    }
                } else {
                    learner.demonstrate(max_steps);
                }
            }
            learner.fit();
        }
        t.set("round", round);
        t.set("expert queries", learner.queries);
        let labelled = learner.label.iter().filter(|answer| answer.is_some()).count();
        t.set("labelled cells", labelled);
        let rate = learner.success_rate(trials, max_steps as usize, round == 0 || round == rounds);
        rates.push(rate);
        chart.add("success", round, rate);
        t.set("success %", rate);
    }
    rates
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Labelled by the expert");
    t.legend("active", "Learner");
    t.legend("target", "Goal");
    let grid = t.grid("expert", &input["world"]);
    let mut view = t.grid("learner", &input["world"]);
    let start = grid.cell(input["start"][0].as_i64(), input["start"][1].as_i64());
    let goal = grid.cell(input["goal"][0].as_i64(), input["goal"][1].as_i64());
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut world = World::new(grid, start, goal, input["slip"].as_f64(), &mut prng);
    world.grid.mark_cell(goal, "target");
    view.mark_cell(goal, "target");
    for cell in 0..world.grid.size() {
        if cell != goal && world.open(cell) {
            let arrow = ARROWS[world.expert_move(cell)];
            let (r, c) = (world.grid.row(cell), world.grid.col(cell));
            world.grid.set_text(r, c, arrow);
        }
    }
    let chart = t.plot("success rate", &["success"], "round", "walks that reach the goal, %");
    let mut learner = Learner::new(&mut world, &mut view, t);
    let method = input["method"].as_str();
    let rounds = input["rounds"].as_i64();
    let rates = train(
        &mut learner,
        method,
        input["demos"].as_i64(),
        rounds,
        input["rollouts"].as_i64(),
        input["trials"].as_i64(),
        input["max_steps"].as_i64(),
        &chart,
        t,
    );
    let last = *rates.last().unwrap();
    if last == 100 {
        t.note(format!("After {rounds} rounds every test walk reaches the goal"));
    } else if method == "dagger" {
        t.note(format!("After {rounds} rounds {last}% of the test walks reach the goal"));
    } else {
        t.note(format!("More demonstrations of the same path add nothing: still {last}% after {rounds} rounds"));
    }
}
