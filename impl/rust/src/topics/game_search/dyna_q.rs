//! Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
//! updates its value of that move (as Q-learning does) and records in its model where the move led and what it
//! earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
//! happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
//! Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//!
//! The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
//! until a real move into the new wall corrects it. Several agents with different n run side by side on the same
//! maze; one of them is drawn.

use algoviz::prelude::*;

// The four moves, in the order of the model table's columns.
const ARROWS: [&str; 4] = ["↑", "→", "↓", "←"];
const ROW_STEP: [i64; 4] = [-1, 0, 1, 0];
const COL_STEP: [i64; 4] = [0, 1, 0, -1];

/// What a move earned and the cell it led to.
#[derive(Clone, Copy, Default)]
struct Outcome {
    reward: f64,
    after: Option<usize>, // None: the move has not been made, so the model knows nothing about it
}

/// The true world: open cells and walls, some of which can change. A move into a wall or off the grid leaves the
/// agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0.
struct Maze {
    grid: TracedGrid,
    start: usize,
    goal: usize,
    closed: Vec<bool>, // walls that are not walls of the grid itself and may open
}

impl Maze {
    fn new(grid: TracedGrid, start: usize, goal: usize, closed: &[usize]) -> Maze {
        let mut flags = vec![false; grid.size()];
        for &cell in closed {
            flags[cell] = true;
        }
        Maze { grid, start, goal, closed: flags }
    }

    fn blocked(&self, r: i64, c: i64) -> bool {
        if r < 0 || r >= self.grid.rows() as i64 || c < 0 || c >= self.grid.cols() as i64 {
            return true;
        }
        self.grid.is_wall(r, c) || self.closed[self.grid.cell(r, c)]
    }

    fn step(&self, cell: usize, mv: usize) -> Outcome {
        let r = self.grid.row(cell) as i64 + ROW_STEP[mv];
        let c = self.grid.col(cell) as i64 + COL_STEP[mv];
        let after = if self.blocked(r, c) { cell } else { self.grid.cell(r, c) };
        Outcome { reward: if after == self.goal { 1.0 } else { 0.0 }, after: Some(after) }
    }

    /// The fewest moves from the start to the goal, by breadth-first search.
    fn shortest(&self) -> i64 {
        let mut distance = vec![-1i64; self.grid.size()];
        distance[self.start] = 0;
        let mut frontier = vec![self.start];
        let mut head = 0;
        while head < frontier.len() {
            let cell = frontier[head];
            head += 1;
            for mv in 0..4 {
                let after = self.step(cell, mv).after.unwrap();
                if distance[after] == -1 {
                    distance[after] = distance[cell] + 1;
                    frontier.push(after);
                }
            }
        }
        distance[self.goal]
    }
}

type Moves = [f64; 4];

/// Q values for every move in every cell, a model of the moves made so far, and its own random numbers.
struct Agent {
    planning: i64,
    alpha: f64,
    gamma: f64,
    epsilon: f64,
    prng: Prng,
    q: Vec<Moves>,
    model: Vec<[Outcome; 4]>,
    seen: Vec<(usize, usize)>, // the moves in the model, in the order they were first made
}

impl Agent {
    fn new(maze: &Maze, planning: i64, alpha: f64, gamma: f64, epsilon: f64, seed: u64) -> Agent {
        let size = maze.grid.size();
        Agent {
            planning,
            alpha,
            gamma,
            epsilon,
            prng: Prng::new(seed),
            q: vec![[0.0; 4]; size],
            model: vec![[Outcome::default(); 4]; size],
            seen: Vec::new(),
        }
    }

    /// The moves with the highest Q value in a cell.
    fn greedy(&self, cell: usize) -> Vec<usize> {
        let mut best = self.q[cell][0];
        for mv in 1..4 {
            if best < self.q[cell][mv] {
                best = self.q[cell][mv];
            }
        }
        (0..4).filter(|&mv| self.q[cell][mv] == best).collect()
    }

    /// Epsilon-greedy: usually a best move (ties broken at random), sometimes any move.
    fn choose(&mut self, cell: usize) -> usize {
        if self.prng.next_double() < self.epsilon {
            return self.prng.next_int(4usize);
        }
        let best = self.greedy(cell);
        if best.len() == 1 {
            return best[0];
        }
        best[self.prng.next_int(best.len())]
    }

    /// The Q-learning update towards the reward plus the discounted value of the best next move.
    fn update(&mut self, maze: &Maze, cell: usize, mv: usize, reward: f64, after: usize) {
        let mut future = 0.0;
        if after != maze.goal {
            future = self.q[after][0];
            for m in 1..4 {
                if future < self.q[after][m] {
                    future = self.q[after][m];
                }
            }
        }
        self.q[cell][mv] += self.alpha * (reward + self.gamma * future - self.q[cell][mv]);
    }

    /// One real episode from the start, with planning after every move. Returns the number of moves.
    fn episode(&mut self, maze: &Maze, max_steps: i64) -> i64 {
        let mut cell = maze.start;
        let mut steps = 0;
        while cell != maze.goal && steps < max_steps {
            let mv = self.choose(cell);
            let outcome = maze.step(cell, mv);
            let after = outcome.after.unwrap();
            self.update(maze, cell, mv, outcome.reward, after);
            if self.model[cell][mv].after.is_none() {
                self.seen.push((cell, mv));
            }
            self.model[cell][mv] = outcome;
            for _ in 0..self.planning {
                let (was, made) = self.seen[self.prng.next_int(self.seen.len())];
                let imagined = self.model[was][made];
                self.update(maze, was, made, imagined.reward, imagined.after.unwrap());
            }
            cell = after;
            steps += 1;
        }
        steps
    }
}

/// Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that gains a
/// row for each cell the agent has moved from.
struct View {
    arrows: Vec<&'static str>,
    rows: Vec<Option<usize>>,
    known: Vec<[Option<usize>; 4]>, // the destination each model cell shows
    table: Option<TracedGrid>,
}

impl View {
    fn new(t: &Tracer, maze: &Maze, show_model: bool) -> View {
        let size = maze.grid.size();
        let table = if show_model { Some(t.table("model", NO_LABELS, &ARROWS)) } else { None };
        View { arrows: vec![""; size], rows: vec![None; size], known: vec![[None; 4]; size], table }
    }

    fn show(&mut self, agent: &Agent, maze: &mut Maze) {
        let grid = &mut maze.grid;
        for cell in 0..grid.size() {
            if cell == maze.goal || grid.is_wall(grid.row(cell), grid.col(cell)) {
                continue;
            }
            let best = agent.greedy(cell)[0];
            let arrow = if agent.q[cell][best] > 0.0 { ARROWS[best] } else { "" };
            if arrow != self.arrows[cell] {
                self.arrows[cell] = arrow;
                let (r, c) = (grid.row(cell), grid.col(cell));
                if arrow.is_empty() {
                    grid.clear(r, c);
                } else {
                    grid.set_text(r, c, arrow);
                }
            }
        }
        let Some(table) = self.table.as_mut() else {
            return;
        };
        let name = |cell: usize| format!("{},{}", grid.row(cell), grid.col(cell));
        for &(cell, mv) in &agent.seen {
            let after = agent.model[cell][mv].after;
            let row = match self.rows[cell] {
                Some(row) => row,
                None => {
                    let row = table.add_labelled_row(&name(cell));
                    self.rows[cell] = Some(row);
                    row
                }
            };
            if self.known[cell][mv] != after {
                if self.known[cell][mv].is_some() {
                    table.mark(row, mv, "rejected");
                }
                self.known[cell][mv] = after;
                let after = after.unwrap();
                table.set_text(row, mv, &if after == cell { "stays".to_string() } else { name(after) });
            }
        }
    }
}

fn cell_at(grid: &TracedGrid, position: &Json) -> usize {
    grid.cell(position[0].as_i64(), position[1].as_i64())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Goal");
    t.legend("active", "Start");
    t.legend("rejected", "Wall that moves / corrected by experience");
    let grid = t.grid("maze", &input["maze"]);
    let start = cell_at(&grid, &input["start"]);
    let goal = cell_at(&grid, &input["goal"]);
    let closed: Vec<usize> = input["closed"].as_array().iter().map(|position| cell_at(&grid, position)).collect();
    let mut maze = Maze::new(grid, start, goal, &closed);
    maze.grid.mark_cell(start, "active");
    maze.grid.mark_cell(goal, "target");
    for &cell in &closed {
        maze.grid.mark_cell(cell, "rejected");
    }
    let plans = input["planning"].as_i64_vec();
    let seed = input["seed"].as_u64();
    let mut agents: Vec<Agent> = plans
        .iter()
        .map(|&n| {
            Agent::new(&maze, n, input["alpha"].as_f64(), input["gamma"].as_f64(), input["epsilon"].as_f64(), seed)
        })
        .collect();
    let shown = input["shown"].as_usize();
    let mut view = View::new(t, &maze, plans[shown] > 0);
    let names: Vec<String> = plans.iter().map(|n| format!("n = {n}")).collect();
    let chart = t.plot_with(
        "steps per episode",
        &names,
        "episode",
        "moves",
        &PlotOptions { log_y: true, ..Default::default() },
    );
    chart.reference("shortest", maze.shortest());
    t.set("planning n", plans[shown]);
    let change = &input["change"];
    let episodes = input["episodes"].as_i64();
    let max_steps = input["max_steps"].as_i64();
    for episode in 1..=episodes {
        if !change.is_null() && episode == change["episode"].as_i64() {
            for position in change["close"].as_array() {
                let cell = cell_at(&maze.grid, position);
                maze.closed[cell] = true;
                maze.grid.mark_cell(cell, "rejected");
            }
            for position in change["open"].as_array() {
                let cell = cell_at(&maze.grid, position);
                maze.closed[cell] = false;
                maze.grid.mark_cell(cell, "idle");
            }
            chart.reference("shortest", maze.shortest());
            t.note("The maze changes. The agents' models still describe the old maze until real moves correct them");
        }
        t.set("episode", episode);
        for (a, agent) in agents.iter_mut().enumerate() {
            let steps = agent.episode(&maze, max_steps);
            chart.add(&names[a], episode, steps);
        }
        view.show(&agents[shown], &mut maze);
    }
    for (a, agent) in agents.iter().enumerate() {
        let mut cell = start;
        let mut visited = vec![false; maze.grid.size()];
        let mut moves = 0;
        while cell != goal && !visited[cell] {
            visited[cell] = true;
            cell = maze.step(cell, agent.greedy(cell)[0]).after.unwrap();
            moves += 1;
        }
        let result =
            if cell == goal { format!("reach the goal in {moves} moves") } else { "never reach the goal".to_string() };
        t.note(format!("{}: following its best moves from the start, it would {}", names[a], result));
    }
}
