//! Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
//! front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
//! another worker at random and steals the task at the back of that worker's queue. The same workload is
//! then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
//! stand-ins: each takes its given number of time units and may spawn further tasks when it ends.

use algoviz::prelude::*;
use std::collections::VecDeque;

/// A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes and
/// takes at the other end. Slots count from the right-hand side of the row, so the front of the queue is
/// its left-most task.
struct Deque {
    row: usize,
    tasks: VecDeque<usize>, // back first
    back: usize,            // the slot of the task at the back
    widest: usize,          // the most slots ever in use
}

impl Deque {
    fn new(row: usize) -> Deque {
        Deque { row, tasks: VecDeque::new(), back: 0, widest: 0 }
    }

    fn is_empty(&self) -> bool {
        self.tasks.is_empty()
    }

    fn push_front(&mut self, table: &mut TracedGrid, task: usize) {
        if self.tasks.is_empty() {
            self.back = 0; // an empty queue starts again at the edge
        }
        let slot = self.back + self.tasks.len();
        self.tasks.push_back(task);
        self.widest = self.widest.max(slot + 1);
        table.set(self.row, Self::column(table, slot), task + 1);
    }

    fn take_front(&mut self, table: &mut TracedGrid) -> usize {
        let task = self.tasks.pop_back().expect("the queue is empty");
        table.clear(self.row, Self::column(table, self.back + self.tasks.len()));
        task
    }

    fn steal_back(&mut self, table: &mut TracedGrid) -> usize {
        table.get(self.row, Self::column(table, self.back)); // the thief looks at the far end of the queue
        table.clear(self.row, Self::column(table, self.back));
        self.back += 1;
        self.tasks.pop_front().expect("the queue is empty")
    }

    fn column(table: &TracedGrid, slot: usize) -> usize {
        table.cols() - 1 - slot
    }
}

struct Workload {
    durations: Vec<i64>,
    spawns: Vec<Vec<usize>>, // the tasks each task spawns when it ends
    start: Vec<Vec<usize>>,  // each worker's tasks, front first
    seed: u64,
}

struct Finished {
    time: i64,
    steals: i64,
    widest: usize, // the most slots any queue needed
}

/// Run every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or "shared" (one
/// queue for all, served in order). Time moves in units: in each, the idle workers look for work in turn,
/// then every busy worker works one unit.
fn simulate(
    queues: &mut TracedGrid,
    timeline: &mut TracedGrid,
    t: &Tracer,
    work: &Workload,
    mode: &str,
    prng: &mut Prng,
) -> Finished {
    let workers = work.start.len();
    let mut deques: Vec<Deque> = (0..workers).map(Deque::new).collect();
    let mut shared: VecDeque<usize> = VecDeque::new();
    let mut left = 0; // tasks not finished yet
    for (w, tasks) in work.start.iter().enumerate() {
        if mode == "shared" {
            shared.extend(tasks.iter().copied());
        } else {
            for &task in tasks.iter().rev() {
                // the first of the list ends up at the front
                deques[w].push_front(queues, task);
            }
        }
        left += tasks.len();
    }
    let mut running: Vec<Option<usize>> = vec![None; workers];
    let mut remaining = vec![0; workers];
    let mut stolen = vec![false; workers];
    let mut steals = 0;
    let mut misses = 0; // attempts to steal from a worker whose queue was empty
    let mut time: i64 = 0;
    while left > 0 {
        t.set("time", time);
        for w in 0..workers {
            if running[w].is_some() {
                continue;
            }
            let mut task = None;
            stolen[w] = false;
            if mode == "shared" {
                task = shared.pop_front();
            } else if !deques[w].is_empty() {
                task = Some(deques[w].take_front(queues));
            } else if mode == "steal" && workers > 1 {
                let mut victim = prng.next_int(workers - 1); // any worker but itself
                if victim >= w {
                    victim += 1;
                }
                let other = &mut deques[victim];
                if !other.is_empty() {
                    task = Some(other.steal_back(queues));
                    stolen[w] = true;
                    steals += 1;
                    t.set("steals", steals);
                } else {
                    misses += 1;
                    t.set("failed steal attempts", misses);
                }
            }
            if let Some(task) = task {
                running[w] = Some(task);
                remaining[w] = work.durations[task];
            }
        }
        for w in 0..workers {
            let Some(task) = running[w] else { continue };
            timeline.set(w, time, task + 1);
            timeline.mark(w, time, if stolen[w] { "frontier" } else { "done" });
            remaining[w] -= 1;
            if remaining[w] > 0 {
                continue;
            }
            running[w] = None;
            left -= 1;
            for &child in &work.spawns[task] {
                left += 1; // subtasks go to the front of the queue of the worker that made them
                if mode == "shared" {
                    shared.push_back(child);
                } else {
                    deques[w].push_front(queues, child);
                }
            }
        }
        time += 1;
    }
    let mut widest = 0;
    for deque in &deques {
        widest = widest.max(deque.widest);
    }
    Finished { time, steals, widest }
}

/// The same simulation with nothing drawn, in tables large enough for any run: a queue never holds more
/// than every task, and some worker is busy in every time unit.
fn dry_run(work: &Workload, mode: &str) -> Finished {
    let quiet = Tracer::none();
    let workers = vec![""; work.start.len()];
    let total: i64 = work.durations.iter().sum();
    let mut queues = quiet.table("queues", &workers, &vec![""; work.durations.len()]);
    let mut timeline = quiet.table("timeline", &workers, &vec![""; total as usize]);
    let mut prng = Prng::new(work.seed);
    simulate(&mut queues, &mut timeline, &quiet, work, mode, &mut prng)
}

fn numbered(name: &str, count: usize) -> Vec<String> {
    (0..count).map(|k| format!("{name}{}", k + 1)).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Own task");
    t.legend("frontier", "Stolen task");
    t.legend("path", "This run");
    let to_tasks = |list: &Json| -> Vec<usize> { list.as_array().iter().map(Json::as_usize).collect() };
    let work = Workload {
        durations: input["durations"].as_i64_vec(),
        spawns: input["spawns"].as_array().iter().map(to_tasks).collect(),
        start: input["queues"].as_array().iter().map(to_tasks).collect(),
        seed: input["seed"].as_u64(),
    };
    let workers = work.start.len();
    let sized = dry_run(&work, "steal"); // how large the two tables must be
    let mut queues = t.table("queues", &numbered("queue ", workers), &vec![""; sized.widest]);
    let units: Vec<String> = (0..sized.time).map(|s| s.to_string()).collect();
    let mut timeline = t.table("timeline", &numbered("worker ", workers), &units);
    t.set("steals", 0);
    t.set("failed steal attempts", 0);
    let mut prng = Prng::new(work.seed);
    let stealing = simulate(&mut queues, &mut timeline, t, &work, "steal", &mut prng);
    let mut compare = t.table("finish time", &["work stealing", "no stealing", "one shared queue"], &["time"]);
    compare.set(0, 0, stealing.time);
    compare.mark(0, 0, "path");
    let alone = dry_run(&work, "none").time;
    compare.set(1, 0, alone);
    let together = dry_run(&work, "shared").time;
    compare.set(2, 0, together);
    t.note(format!(
        "With {}{} the work is done at time {}. Without stealing it takes {alone}; one shared queue takes {together}, \
         but every take from it is a point where the workers contend",
        stealing.steals,
        if stealing.steals == 1 { " steal" } else { " steals" },
        stealing.time
    ));
}
