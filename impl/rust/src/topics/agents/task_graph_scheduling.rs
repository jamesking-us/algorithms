//! Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
//! claim work from one shared list. A task goes on the list when everything it depends on is done; an
//! idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
//! attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.

use algoviz::prelude::*;

const STATE: usize = 0; // the columns of the board
const AGENT: usize = 1;
const START: usize = 2;
const END: usize = 3;
const TRIES: usize = 4;
const COLUMNS: [&str; 5] = ["state", "agent", "start", "end", "tries"];

#[allow(dead_code)]
struct Schedule {
    finish: i64,     // when the last task ends
    start: Vec<i64>, // for every task, the start of its successful attempt
    end: Vec<i64>,
}

/// Put a task that nothing blocks any more on the shared list.
fn post(g: &TracedGraph, board: &mut TracedGrid, ready: &mut TracedQueue<usize>, u: usize) {
    ready.push(u);
    g.mark_node(u, "frontier");
    board.set_text(u, STATE, "ready");
    board.mark(u, STATE, "frontier");
}

/// Run every task of the graph with `agents` agents. An edge u -> v says v depends on u; the graph has no
/// cycle. failures[u] is how many attempts at task u fail before one succeeds.
fn schedule(
    g: &TracedGraph,
    board: &mut TracedGrid,
    ready: &mut TracedQueue<usize>,
    t: &Tracer,
    durations: &[i64],
    agents: usize,
    failures: &[i64],
) -> Schedule {
    let n = g.size();
    let mut waiting = vec![0; n]; // dependencies of each task that are not done yet
    for edge in g.edges() {
        waiting[edge.v] += 1;
    }
    let mut left = failures.to_vec(); // failures still to come
    let mut tries = vec![0; n];
    let mut start = vec![0; n];
    let mut end = vec![0; n];
    let mut holds: Vec<Option<usize>> = vec![None; agents]; // the task each agent is working on, if any
    let mut until = vec![0; agents]; // when that task's attempt ends
    let mut time: i64 = 0;
    t.set("time", time);
    for u in 0..n {
        if waiting[u] == 0 {
            post(g, board, ready, u);
        } else {
            board.set_text(u, STATE, "wait");
        }
    }
    let mut done = 0;
    while done < n {
        // Every idle agent claims the task at the head of the shared list.
        for a in 0..agents {
            if holds[a].is_none() && !ready.is_empty() {
                let u = ready.pop();
                holds[a] = Some(u);
                until[a] = time + durations[u];
                tries[u] += 1;
                start[u] = time;
                g.mark_node(u, "active");
                board.set_text(u, STATE, "run");
                board.mark(u, STATE, "active");
                board.set(u, AGENT, a + 1);
                board.set(u, START, time);
                board.set(u, TRIES, tries[u]);
            }
        }
        // Nothing changes until an attempt ends: the clock jumps to the earliest end.
        time = -1;
        for a in 0..agents {
            if holds[a].is_some() && (time < 0 || until[a] < time) {
                time = until[a];
            }
        }
        t.set("time", time);
        for a in 0..agents {
            let Some(u) = holds[a] else { continue };
            if until[a] != time {
                continue;
            }
            holds[a] = None;
            if left[u] > 0 {
                // the attempt failed: back on the list for whoever is free
                left[u] -= 1;
                g.mark_node(u, "rejected");
                board.set_text(u, STATE, "fail");
                board.mark(u, STATE, "rejected");
                t.note(format!("The attempt at {} fails at time {time}: the task goes back on the list", g.label(u)));
                ready.push(u);
                continue;
            }
            done += 1;
            end[u] = time;
            g.mark_node(u, "done");
            board.set(u, END, time);
            board.set_text(u, STATE, "done");
            board.mark(u, STATE, "done");
            for v in g.neighbors(u) {
                waiting[v] -= 1;
                if waiting[v] == 0 {
                    post(g, board, ready, v); // its last dependency is done: no longer blocked
                }
            }
        }
    }
    Schedule { finish: time, start, end }
}

fn labels(g: &TracedGraph) -> Vec<String> {
    (0..g.size()).map(|u| g.label(u).to_string()).collect()
}

/// The finish time with a pool of the given size, worked out without drawing anything.
fn finish_time(input: &Json, agents: usize) -> i64 {
    let quiet = Tracer::none();
    let g = quiet.graph("tasks", &input["graph"]);
    let mut board = quiet.table("board", &labels(&g), &COLUMNS);
    let mut ready = quiet.queue("task list");
    schedule(
        &g,
        &mut board,
        &mut ready,
        &quiet,
        &input["durations"].as_i64_vec(),
        agents,
        &input["failures"].as_i64_vec(),
    )
    .finish
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Ready");
    t.legend("active", "Running");
    t.legend("done", "Done");
    t.legend("rejected", "Failed");
    t.legend("path", "This run");
    let g = t.graph("tasks", &input["graph"]);
    let n = g.size();
    let mut board = t.table("board", &labels(&g), &COLUMNS);
    let mut ready = t.queue_of("task list", "tasks");
    let agents = input["agents"].as_usize();
    schedule(&g, &mut board, &mut ready, t, &input["durations"].as_i64_vec(), agents, &input["failures"].as_i64_vec());
    // The same plan with pools of other sizes.
    let mut pool = t.table("pool", &["1 agent", "2 agents", "3 agents", "no limit"], &["finish time"]);
    for k in 1..=3 {
        pool.set(k - 1, 0, finish_time(input, k));
        if k == agents {
            pool.mark(k - 1, 0, "path");
        }
    }
    let shortest = finish_time(input, n); // an agent for every task: only the dependencies hold anything back
    pool.set(3, 0, shortest);
    t.note(format!(
        "With an agent for every task the plan still takes {shortest}: the chains of dependent tasks, not the size of \
         the pool, set that floor"
    ));
}
