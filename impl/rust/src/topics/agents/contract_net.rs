//! Contract-net task allocation: a manager announces each task to every worker agent, the workers that
//! can do it bid the time at which they would finish it, and the manager awards the task to the earliest
//! bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
//! with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
//! while idle workers steal queued tasks from busy ones.
//!
//! No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
//! differ from what the work really costs it.

use algoviz::prelude::*;

const MANAGER: usize = 0; // node 0 of the graph; worker w is node w + 1

struct Worker {
    name: String,
    cost: Vec<i64>,   // ticks per unit of each kind of task; 0 means it lacks the skill
    claims: Vec<i64>, // what it believes those costs are, and bids with
}

impl Worker {
    fn can(&self, kind: usize) -> bool {
        self.cost[kind] > 0
    }
}

struct Task {
    kind: usize,
    size: i64,
}

type Queues = Vec<Vec<usize>>;

/// When a worker believes it will finish its queue.
fn promised_finish(worker: &Worker, tasks: &[Task], queue: &[usize]) -> i64 {
    let mut total = 0;
    for &i in queue {
        let task = &tasks[i];
        total += task.size * worker.claims[task.kind];
    }
    total
}

/// Deal the tasks in turn to the next worker that has the skill. Return each worker's queue.
fn round_robin(workers: &[Worker], tasks: &[Task]) -> Queues {
    let mut queues: Queues = vec![Vec::new(); workers.len()];
    let mut turn = 0;
    for i in 0..tasks.len() {
        while !workers[turn % workers.len()].can(tasks[i].kind) {
            turn += 1;
        }
        queues[turn % workers.len()].push(i);
        turn += 1;
    }
    queues
}

/// When each worker finishes its queue, at its real costs.
fn finish_times(workers: &[Worker], tasks: &[Task], queues: &Queues) -> Vec<i64> {
    let mut out = Vec::new();
    for w in 0..workers.len() {
        let mut total = 0;
        for &i in &queues[w] {
            let task = &tasks[i];
            total += task.size * workers[w].cost[task.kind];
        }
        out.push(total);
    }
    out
}

fn max_of(values: &[i64]) -> i64 {
    let mut best = values[0];
    for &v in values {
        if v > best {
            best = v;
        }
    }
    best
}

/// Deal round robin, then let a worker whose queue is empty take the last task from the longest queue it
/// has the skill for. Return when the last task finishes.
fn work_stealing(workers: &[Worker], tasks: &[Task]) -> i64 {
    let mut queues = round_robin(workers, tasks);
    let n = workers.len();
    let mut free_at = vec![0i64; n];
    let mut retired = vec![false; n];
    while retired.contains(&false) {
        let mut w = n;
        for v in 0..n {
            if !retired[v] && (w == n || free_at[v] < free_at[w]) {
                w = v;
            }
        }
        let task;
        if !queues[w].is_empty() {
            task = queues[w].remove(0);
        } else {
            let mut victim: Option<usize> = None;
            for v in 0..n {
                if !queues[v].is_empty()
                    && workers[w].can(tasks[queues[v][queues[v].len() - 1]].kind)
                    && victim.is_none_or(|b| queues[v].len() > queues[b].len())
                {
                    victim = Some(v);
                }
            }
            let Some(victim) = victim else {
                retired[w] = true; // nothing left that it can do
                continue;
            };
            task = queues[victim].pop().unwrap();
        }
        let t = &tasks[task];
        free_at[w] += t.size * workers[w].cost[t.kind];
    }
    max_of(&free_at)
}

/// Announce every task in order and award it to the earliest bid. Return each worker's tasks and the
/// number of messages sent.
fn contract_net(
    g: &TracedGraph,
    bids: &mut TracedGrid,
    workers: &[Worker],
    tasks: &[Task],
    names: &[String],
    capacity: usize,
    t: &Tracer,
) -> (Queues, i64) {
    let mut queues: Queues = vec![Vec::new(); workers.len()];
    let mut promised = vec![0i64; workers.len()]; // when each worker believes it will be done with what it has won
    let mut messages = 0;
    let n = workers.len();
    for i in 0..tasks.len() {
        let task = &tasks[i];
        t.set("announced", names[i].as_str());
        g.mark_node(MANAGER, "active");
        messages += n as i64;
        let mut best: Option<usize> = None;
        let mut best_bid = 0;
        for w in 0..n {
            let worker = &workers[w];
            if !worker.can(task.kind) {
                bids.set_text(i, w, "-");
                continue;
            }
            if queues[w].len() >= capacity {
                bids.set_text(i, w, "busy");
                g.label_edge(MANAGER, w + 1, "busy");
                messages += 1;
                continue;
            }
            let bid = promised[w] + task.size * worker.claims[task.kind];
            bids.set(i, w, bid);
            g.label_edge(MANAGER, w + 1, &format!("bid {bid}"));
            messages += 1;
            if best.is_none() || bid < best_bid {
                best = Some(w);
                best_bid = bid;
            }
        }
        let best = match best {
            Some(best) => best,
            None => {
                // every worker that could do it is full: give it to the one that will be free first
                let mut first: Option<usize> = None;
                for w in 0..n {
                    if workers[w].can(task.kind) && first.is_none_or(|b| promised[w] < promised[b]) {
                        first = Some(w);
                    }
                }
                let best = first.unwrap();
                let chosen = &workers[best];
                best_bid = promised[best] + task.size * chosen.claims[task.kind];
                t.note(format!(
                    "Every worker that can do {} is busy: the manager waits for {}, the first to free up",
                    names[i], chosen.name
                ));
                bids.set(i, best, best_bid);
                best
            }
        };
        bids.mark(i, best, "done");
        g.label_edge(MANAGER, best + 1, &format!("award {}", names[i]));
        messages += 1;
        queues[best].push(i);
        promised[best] = best_bid;
        g.set_value(best + 1, best_bid);
        t.set("messages", messages);
    }
    g.mark_node(MANAGER, "done");
    (queues, messages)
}

/// Run the contract net, then compare it with round robin and work stealing. Return the three finishing
/// times of the last task, in that order.
fn allocate(
    g: &TracedGraph,
    workers: &[Worker],
    tasks: &[Task],
    names: &[String],
    capacity: usize,
    t: &Tracer,
) -> Vec<i64> {
    let columns: Vec<&str> = workers.iter().map(|w| w.name.as_str()).collect();
    let mut bids = t.table("bids", names, &columns);
    let (queues, messages) = contract_net(g, &mut bids, workers, tasks, names, capacity, t);
    let actual = finish_times(workers, tasks, &queues);
    for w in 0..workers.len() {
        let node = w + 1;
        g.set_value(node, actual[w]);
        let promised = promised_finish(&workers[w], tasks, &queues[w]);
        if actual[w] > promised {
            g.mark_node(node, "rejected");
            t.note(format!(
                "{} promised to finish at {promised} but takes until {}: its estimates were too low",
                workers[w].name, actual[w]
            ));
        }
    }
    let dealt = finish_times(workers, tasks, &round_robin(workers, tasks));
    let makespans = vec![max_of(&actual), max_of(&dealt), work_stealing(workers, tasks)];
    let chart =
        t.labelled_array("last task done", makespans.clone(), &["contract net", "round robin", "work stealing"]);
    let mut best = makespans[0];
    for &m in &makespans {
        if m < best {
            best = m;
        }
    }
    for k in 0..3 {
        if makespans[k] == best {
            chart.mark(k, "done");
        }
    }
    t.note(format!(
        "Last task done at tick {} with the contract net, {} round robin, {} with work stealing. The contract net \
         sent {messages} messages; dealing sends {}",
        makespans[0],
        makespans[1],
        makespans[2],
        tasks.len()
    ));
    makespans
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Announcing");
    t.legend("done", "Awarded");
    t.legend("rejected", "Late");
    let kinds = input["kinds"].as_string_vec();
    let mut workers = Vec::new();
    for spec in input["workers"].as_array() {
        let cost = spec["cost"].as_i64_vec();
        let claims = if spec.contains("claims") { spec["claims"].as_i64_vec() } else { cost.clone() };
        workers.push(Worker { name: spec["name"].as_str().to_string(), cost, claims });
    }
    let mut tasks = Vec::new();
    let mut names = Vec::new();
    for task in input["tasks"].as_array() {
        let kind = task["kind"].as_str();
        let size = task["size"].as_i64();
        let index = kinds.iter().position(|k| k == kind).unwrap_or(kinds.len());
        tasks.push(Task { kind: index, size });
        names.push(format!("{} {kind} {size}", task["name"].as_str()));
    }
    let g = t.graph("agents", &input["graph"]);
    allocate(&g, &workers, &tasks, &names, input["capacity"].as_usize(), t);
}
