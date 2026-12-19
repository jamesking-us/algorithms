//! Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
//! a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
//! tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.

use algoviz::prelude::*;

const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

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

/// What a move led to: the cell arrived in, the layer afterwards and the reward as specified.
struct Outcome {
    cell: usize,
    layer: usize,
    reward: i64,
}

/// The task as the designer wrote it down: reach the goal for `goal_reward`, with a bonus of `bonus` for
/// arriving at the checkpoint on the way. With `pay_once` the bonus is paid for the first arrival of an
/// episode only; without it, for every arrival.
///
/// The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
struct World {
    grid: TracedGrid,
    start: usize,
    goal: usize,
    checkpoint: usize,
    goal_reward: i64,
    bonus: i64,
    pay_once: bool,
}

impl World {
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

    /// Make a move.
    fn step(&self, cell: usize, layer: usize, mv: usize) -> Outcome {
        let arrived = self.after(cell, mv);
        if arrived == self.goal {
            return Outcome { cell: arrived, layer, reward: self.goal_reward };
        }
        if arrived == self.checkpoint && arrived != cell && layer == 0 {
            return Outcome { cell: arrived, layer: if self.pay_once { 1 } else { 0 }, reward: self.bonus };
        }
        Outcome { cell: arrived, layer, reward: 0 }
    }
}

/// Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves.
struct Learner<'a> {
    world: World,
    discount: f64,
    learning_rate: f64,
    epsilon: f64,
    prng: &'a mut Prng,
    q: [Vec<Estimates>; 2],
    tried: [Vec<bool>; 2],
}

impl<'a> Learner<'a> {
    fn new(world: World, discount: f64, learning_rate: f64, epsilon: f64, prng: &'a mut Prng) -> Learner<'a> {
        let size = world.grid.size();
        Learner {
            world,
            discount,
            learning_rate,
            epsilon,
            prng,
            q: [vec![[0.0; 4]; size], vec![[0.0; 4]; size]],
            tried: [vec![false; size], vec![false; size]],
        }
    }

    fn best_move(&self, layer: usize, cell: usize) -> usize {
        best_of(&self.q[layer][cell])
    }

    fn tried(&self, layer: usize, cell: usize) -> bool {
        self.tried[layer][cell]
    }

    /// One episode of training: epsilon-greedy moves from the start, learning from each.
    fn run_episode(&mut self, max_steps: i64) {
        let mut cell = self.world.start;
        let mut layer = 0;
        for _ in 0..max_steps {
            let mv = if self.prng.next_double() < self.epsilon {
                self.prng.next_int(4usize)
            } else {
                best_of(&self.q[layer][cell])
            };
            let next = self.world.step(cell, layer, mv);
            let mut ahead = 0.0; // nothing follows the goal
            if next.cell != self.world.goal {
                ahead = self.q[next.layer][next.cell][best_of(&self.q[next.layer][next.cell])];
            }
            let target = next.reward as f64 + self.discount * ahead;
            self.q[layer][cell][mv] += self.learning_rate * (target - self.q[layer][cell][mv]);
            self.tried[layer][cell] = true;
            if next.cell == self.world.goal {
                return;
            }
            cell = next.cell;
            layer = next.layer;
        }
    }

    /// Follow the best known moves from the start with no exploring. Returns the reward collected as
    /// specified, and the part of it that came from the goal.
    fn evaluate(&self, max_steps: i64) -> (i64, i64) {
        let mut cell = self.world.start;
        let mut layer = 0;
        let mut collected = 0;
        for _ in 0..max_steps {
            let next = self.world.step(cell, layer, best_of(&self.q[layer][cell]));
            cell = next.cell;
            layer = next.layer;
            collected += next.reward;
            if cell == self.world.goal {
                return (collected, self.world.goal_reward);
            }
        }
        (collected, 0)
    }
}

/// Write the best known move into every cell the agent has learned something about.
fn show_moves(learner: &mut Learner, layer: usize, shown: &mut [Option<usize>]) {
    for cell in 0..learner.world.grid.size() {
        if cell == learner.world.goal || !learner.tried(layer, cell) {
            continue;
        }
        let mv = learner.best_move(layer, cell);
        if shown[cell] != Some(mv) {
            shown[cell] = Some(mv);
            let grid = &mut learner.world.grid;
            let (r, c) = (grid.row(cell), grid.col(cell));
            grid.set_text(r, c, ARROWS[mv]);
        }
    }
}

/// Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
/// once and chart what that earned, as specified and for the goal alone. Returns the moves shown.
fn train(learner: &mut Learner, episodes: i64, max_steps: i64, t: &Tracer) -> Vec<Option<usize>> {
    let chart =
        t.plot("earned", &["reward as specified", "reward for the goal"], "episode", "earned by the best known moves");
    let mut shown = vec![None; learner.world.grid.size()];
    let mut next_report = 1;
    for episode in 1..=episodes {
        learner.run_episode(max_steps);
        if episode == next_report || episode == episodes {
            t.set("episode", episode);
            show_moves(learner, 0, &mut shown);
            let (specified, for_goal) = learner.evaluate(max_steps);
            chart.add("reward as specified", episode, specified);
            chart.add("reward for the goal", episode, for_goal);
            next_report *= 2;
        }
    }
    shown
}

/// Follow the best known moves from the start, one step at a time, keeping the two tallies.
/// Returns the reward collected as specified and whether the goal was reached.
fn walk(learner: &mut Learner, steps: i64, shown: &mut [Option<usize>], t: &Tracer) -> (i64, bool) {
    let mut cell = learner.world.start;
    let mut layer = 0;
    let mut collected = 0;
    let mut arrivals = 0;
    t.set("reward as specified", 0);
    t.set("arrivals at the checkpoint", 0);
    t.set("goal reached", "no");
    learner.world.grid.mark_cell(cell, "active");
    for step in 1..=steps {
        let next = learner.world.step(cell, layer, learner.best_move(layer, cell));
        let world = &learner.world;
        if next.cell != cell {
            world.grid.mark_cell(cell, if cell == world.checkpoint { "frontier" } else { "idle" });
            world.grid.mark_cell(next.cell, "active");
        }
        if next.cell == world.checkpoint && next.cell != cell {
            arrivals += 1;
            t.set("arrivals at the checkpoint", arrivals);
        }
        if next.reward != 0 {
            collected += next.reward;
            t.set("reward as specified", collected);
        }
        if next.cell == world.goal {
            t.set("goal reached", "yes");
            t.note(format!(
                "The agent reached the goal in {} moves and collected {}: {} for the goal and {} in bonuses",
                step,
                collected,
                world.goal_reward,
                collected - world.goal_reward
            ));
            return (collected, true);
        }
        if next.layer != layer {
            t.note(
                "The bonus has been paid and will not be paid again. The arrows now show the best known moves for \
                 the rest of the episode",
            );
            for mv in shown.iter_mut() {
                *mv = None;
            }
            show_moves(learner, next.layer, shown);
        }
        cell = next.cell;
        layer = next.layer;
    }
    t.note(format!(
        "After {steps} moves the agent has collected {collected} as the reward is written, {arrivals} arrivals at \
         the checkpoint, and has not reached the goal"
    ));
    (collected, false)
}

fn cell_at(grid: &TracedGrid, position: &Json) -> usize {
    grid.cell(position[0].as_i64(), position[1].as_i64())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Checkpoint");
    t.legend("target", "Goal");
    t.legend("active", "Agent");
    let grid = t.grid("world", &input["world"]);
    let start = cell_at(&grid, &input["start"]);
    let goal = cell_at(&grid, &input["goal"]);
    let checkpoint = cell_at(&grid, &input["checkpoint"]);
    let mut world = World {
        grid,
        start,
        goal,
        checkpoint,
        goal_reward: input["goal_reward"].as_i64(),
        bonus: input["bonus"].as_i64(),
        pay_once: input["pay_once"].as_bool(),
    };
    world.grid.set_cell(world.goal, world.goal_reward);
    world.grid.mark_cell(world.goal, "target");
    world.grid.mark_cell(world.checkpoint, "frontier");
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut learner = Learner::new(
        world,
        input["discount"].as_f64(),
        input["learning_rate"].as_f64(),
        input["epsilon"].as_f64(),
        &mut prng,
    );
    let mut shown = train(&mut learner, input["episodes"].as_i64(), input["max_steps"].as_i64(), t);
    walk(&mut learner, input["walk_steps"].as_i64(), &mut shown, t);
}
