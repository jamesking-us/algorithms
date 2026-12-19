//! Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.

use algoviz::prelude::*;

const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"]; // the four moves, in the order neighbours are listed
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

/// The open cells of a map as the states of a graph, with an arrow to each open cell next door.
struct GridWorld {
    state: Vec<Vec<Option<usize>>>, // the state of each open cell
    rows: usize,
    cols: usize,
    row: Vec<usize>,
    col: Vec<usize>,
}

impl GridWorld {
    fn new(cells: &Json) -> Self {
        let rows = cells.len();
        let cols = cells[0].as_str().len();
        let mut world = GridWorld { state: vec![vec![None; cols]; rows], rows, cols, row: Vec::new(), col: Vec::new() };
        for r in 0..rows {
            let line = cells[r].as_str().as_bytes();
            for c in 0..cols {
                if line[c] != b'#' {
                    world.state[r][c] = Some(world.row.len());
                    world.row.push(r);
                    world.col.push(c);
                }
            }
        }
        world
    }

    /// The state one move away, or None if a wall or the edge is in the way.
    fn next_to(&self, s: usize, mv: usize) -> Option<usize> {
        let r = self.row[s] as i64 + ROW_STEP[mv];
        let c = self.col[s] as i64 + COL_STEP[mv];
        if r < 0 || r >= self.rows as i64 || c < 0 || c >= self.cols as i64 {
            return None;
        }
        self.state[r as usize][c as usize]
    }

    /// States where the cells are; the exits have no way out.
    fn drawing(&self, goal: usize, pit: usize) -> Json {
        let mut nodes = Vec::new();
        let mut edges = Vec::new();
        for s in 0..self.row.len() {
            let x = (self.col[s] as f64 + 0.5) / self.cols as f64;
            let y = (self.row[s] as f64 + 0.5) / self.rows as f64;
            let label = format!("{},{}", self.row[s], self.col[s]);
            nodes.push(Json::object(vec![("label", Json::from(label)), ("x", Json::from(x)), ("y", Json::from(y))]));
            if s != goal && s != pit {
                for mv in 0..4 {
                    if let Some(target) = self.next_to(s, mv) {
                        edges.push(Json::from(vec![s, target]));
                    }
                }
            }
        }
        Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
    }
}

/// The exits of the world, what every other move earns, and how much a step later is worth now.
struct Rewards {
    goal: usize,
    pit: usize,
    step_reward: f64,
    discount: f64,
}

/// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
/// other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
struct PolicyIteration<'a> {
    world: &'a GridWorld,
    graph: &'a TracedGraph,
    goal: usize,
    pit: usize,
    step_reward: f64,
    discount: f64,
    t: &'a Tracer,
    values: Vec<f64>,
    policy: Vec<Option<usize>>, // the state each state's arrow leads to; None at the exits
}

impl<'a> PolicyIteration<'a> {
    fn new(world: &'a GridWorld, graph: &'a TracedGraph, rewards: Rewards, t: &'a Tracer) -> Self {
        let mut values = vec![0.0; graph.size()];
        values[rewards.goal] = 1.0;
        values[rewards.pit] = -1.0;
        PolicyIteration {
            world,
            graph,
            goal: rewards.goal,
            pit: rewards.pit,
            step_reward: rewards.step_reward,
            discount: rewards.discount,
            t,
            values,
            policy: vec![None; graph.size()],
        }
    }

    /// Alternate evaluation and improvement until no arrow changes. Returns the number of rounds.
    fn solve(&mut self, first_move: usize, tolerance: f64, max_sweeps: i64) -> i64 {
        self.first_policy(first_move);
        let mut rounds = 0;
        loop {
            rounds += 1;
            self.t.set("round", rounds);
            let sweeps = self.evaluate(tolerance, max_sweeps, rounds == 1);
            if sweeps == max_sweeps {
                self.t.note(format!(
                    "The values of this policy stopped at the limit of {max_sweeps} sweeps, still changing"
                ));
            } else {
                self.t.note(format!("The values of this policy settled after {sweeps} sweeps. Now improve it"));
            }
            let changed = self.improve();
            if changed == 0 {
                self.t.note(format!("No arrow changed: the policy is optimal after {rounds} rounds"));
                return rounds;
            }
            if changed == 1 {
                self.t.note("1 arrow changed; work out what the new policy is worth");
            } else {
                self.t.note(format!("{changed} arrows changed; work out what the new policy is worth"));
            }
        }
    }

    /// Follow the arrows from the start until the game ends or a state comes round again.
    fn follow(&self, start: usize) -> Vec<usize> {
        let mut path = vec![start];
        let mut seen = vec![false; self.graph.size()];
        let mut s = start;
        self.graph.mark_node(s, "path");
        while self.chooses(s) && !seen[s] {
            seen[s] = true;
            let next = self.policy[s].expect("a state with a choice has an arrow");
            self.graph.mark_edge(s, next, "path");
            s = next;
            self.graph.mark_node(s, "path");
            path.push(s);
        }
        let steps = (path.len() - 1).to_string();
        if s == self.goal {
            self.t.note(format!("From the start the policy reaches the goal in {steps} steps"));
        } else if s == self.pit {
            self.t.note(format!(
                "From the start the policy walks into the pit after {steps} steps: every other way costs more"
            ));
        } else {
            self.t.note("From the start the policy goes round in a circle: nothing makes an exit worth reaching");
        }
        path
    }

    /// Whether the player has a move to choose in this state.
    fn chooses(&self, s: usize) -> bool {
        s != self.goal && s != self.pit && self.policy[s].is_some()
    }

    /// Every cell starts with the same move where it can make it, or the next one clockwise that it can.
    fn first_policy(&mut self, first_move: usize) {
        for s in 0..self.graph.size() {
            if s == self.goal || s == self.pit {
                continue;
            }
            for turn in 0..4 {
                if let Some(target) = self.world.next_to(s, (first_move + turn) % 4) {
                    self.policy[s] = Some(target);
                    self.graph.mark_edge(s, target, "tree");
                    break;
                }
            }
        }
    }

    /// The worth of moving to a state: the step reward now, and the state's value, discounted, from then on.
    fn worth(&self, target: usize) -> f64 {
        self.step_reward + self.discount * self.values[target]
    }

    /// One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place.
    fn sweep(&mut self) -> f64 {
        let mut largest: f64 = 0.0;
        for s in 0..self.graph.size() {
            let Some(next) = self.policy[s].filter(|_| self.chooses(s)) else {
                continue;
            };
            self.graph.mark_node(s, "active");
            let value = self.worth(next);
            let mut change = value - self.values[s];
            if change < 0.0 {
                change = -change;
            }
            largest = largest.max(change);
            self.values[s] = value;
            self.graph.set_value(s, value);
            self.graph.mark_node(s, "idle");
        }
        largest
    }

    /// Find what the current policy is worth from every cell by sweeping until the values settle.
    ///
    /// With `shown` the first sweep is recorded state by state; the rest only by their result.
    fn evaluate(&mut self, tolerance: f64, max_sweeps: i64, shown: bool) -> i64 {
        let before = self.values.clone();
        if !shown {
            self.t.pause();
        }
        let mut sweeps = 0;
        loop {
            let change = self.sweep();
            sweeps += 1;
            if sweeps == 1 && shown {
                self.t.note("Later sweeps repeat these steps until no value moves by more than the tolerance");
                self.t.pause();
            }
            if change < tolerance || sweeps == max_sweeps {
                break;
            }
        }
        self.t.resume();
        for s in 0..self.graph.size() {
            if self.values[s] != before[s] {
                self.graph.set_value(s, self.values[s]); // what the unrecorded sweeps changed
            }
        }
        sweeps
    }

    /// Point every arrow at the neighbour that is worth most, if it is better than where it points now.
    fn improve(&mut self) -> i64 {
        let mut changed = 0;
        for s in 0..self.graph.size() {
            let Some(current) = self.policy[s].filter(|_| self.chooses(s)) else {
                continue;
            };
            self.graph.mark_node(s, "active");
            let mut best = current;
            let mut best_worth = self.worth(best);
            for target in self.graph.neighbors(s) {
                let worth = self.worth(target);
                if worth > best_worth {
                    // only a strictly better move replaces the current one
                    best = target;
                    best_worth = worth;
                }
            }
            if best != current {
                self.graph.mark_edge(s, current, "idle");
                self.graph.mark_edge(s, best, "tree");
                self.policy[s] = Some(best);
                changed += 1;
            }
            self.graph.mark_node(s, "idle");
        }
        changed
    }
}

fn state_at(world: &GridWorld, position: &Json) -> usize {
    world.state[position[0].as_usize()][position[1].as_usize()].expect("the position is an open cell")
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "Policy");
    let world = GridWorld::new(&input["world"]["cells"]);
    let start = state_at(&world, &input["start"]);
    let goal = state_at(&world, &input["goal"]);
    let pit = state_at(&world, &input["pit"]);
    let graph = t.graph("world", &world.drawing(goal, pit));
    graph.set_value(goal, 1.0);
    graph.mark_node(goal, "target");
    graph.set_value(pit, -1.0);
    graph.mark_node(pit, "rejected");
    let rewards =
        Rewards { goal, pit, step_reward: input["step_reward"].as_f64(), discount: input["discount"].as_f64() };
    let mut solver = PolicyIteration::new(&world, &graph, rewards, t);
    let first = input["first_move"].as_str();
    let mut first_move = 0;
    while ARROWS[first_move] != first {
        first_move += 1;
    }
    solver.solve(first_move, input["tolerance"].as_f64(), input["max_sweeps"].as_i64());
    solver.follow(start);
}
