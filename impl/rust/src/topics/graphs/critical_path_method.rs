//! Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.

use algoviz::prelude::*;

// The rows of the table.
const DURATION: usize = 0;
const EARLY_START: usize = 1;
const EARLY_FINISH: usize = 2;
const LATE_START: usize = 3;
const LATE_FINISH: usize = 4;
const SLACK: usize = 5;

/// Kahn's algorithm, untraced except for the order it produces.
fn topological_order(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut indegree = vec![0; g.size()];
    let mut successors: Vec<Vec<usize>> = vec![Vec::new(); g.size()];
    for e in g.edges() {
        indegree[e.v] += 1;
        successors[e.u].push(e.v);
    }
    let mut order = t.list_of("order", "g");
    let mut ready = Vec::new();
    for u in 0..g.size() {
        if indegree[u] == 0 {
            ready.push(u);
        }
    }
    let mut head = 0;
    while head < ready.len() {
        let u = ready[head];
        order.append(u);
        for &v in &successors[u] {
            indegree[v] -= 1;
            if indegree[v] == 0 {
                ready.push(v);
            }
        }
        head += 1;
    }
    order.items().to_vec()
}

/// Return the length of the project and the slack of every task.
///
/// Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
/// The graph must have no cycle.
fn critical_path(g: &TracedGraph, schedule: &mut TracedGrid, t: &Tracer, duration: &[i64]) -> (i64, Vec<i64>) {
    let n = g.size();
    for u in 0..n {
        schedule.set(DURATION, u, duration[u]);
        g.set_value(u, 0);
    }
    let order = topological_order(g, t);

    // Forward pass: a task can start once the last of the tasks before it has finished.
    let mut early_start = vec![0; n];
    let mut early_finish = vec![0; n];
    for &u in &order {
        g.mark_node(u, "active");
        schedule.set(EARLY_START, u, early_start[u]);
        early_finish[u] = early_start[u] + duration[u];
        schedule.set(EARLY_FINISH, u, early_finish[u]);
        for v in g.neighbors(u) {
            if early_finish[u] > early_start[v] {
                early_start[v] = early_finish[u];
                g.set_value(v, early_start[v]);
            }
        }
        g.mark_node(u, "visited");
    }
    let mut length = 0;
    for u in 0..n {
        length = length.max(early_finish[u]);
    }
    t.set("project length", length);

    // Backward pass: a task must finish before the first of the tasks after it has to start.
    t.note("Backward pass, from the end: the latest each task may finish without delaying the project");
    for u in 0..n {
        g.clear_value(u);
    }
    let mut late_start = vec![0; n];
    let mut late_finish = vec![length; n];
    let mut slack = vec![0; n];
    for &u in order.iter().rev() {
        g.mark_node(u, "active");
        for v in g.neighbors(u) {
            if late_start[v] < late_finish[u] {
                late_finish[u] = late_start[v];
            }
        }
        schedule.set(LATE_FINISH, u, late_finish[u]);
        late_start[u] = late_finish[u] - duration[u];
        schedule.set(LATE_START, u, late_start[u]);
        slack[u] = late_start[u] - early_start[u];
        schedule.set(SLACK, u, slack[u]);
        g.set_value(u, slack[u]);
        g.mark_node(u, if slack[u] == 0 { "path" } else { "done" });
    }

    // A dependency is critical when it joins two critical tasks with no gap between them.
    for e in g.edges() {
        if slack[e.u] == 0 && slack[e.v] == 0 && early_finish[e.u] == early_start[e.v] {
            g.mark_edge(e.u, e.v, "path");
        }
    }
    (length, slack)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Critical");
    t.legend("done", "Has slack");
    let g = t.graph("g", &input["graph"]);
    let labels: Vec<String> = (0..g.size()).map(|u| g.label(u).to_string()).collect();
    let mut schedule = t.table(
        "schedule",
        &["duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"],
        &labels,
    );
    critical_path(&g, &mut schedule, t, &input["durations"].as_i64_vec());
}
