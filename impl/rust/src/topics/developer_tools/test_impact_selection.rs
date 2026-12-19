//! Test impact selection: after a change, run only the tests that the change can affect. The build
//! knows which file imports which. From the changed file, follow those edges to everything that imports it,
//! directly or through other files; the tests reached that way are selected and the rest are skipped. The
//! answer is only as good as the graph: an import made while the program runs is on no list, and a test
//! that depends on it is skipped although the change can break it.

use algoviz::prelude::*;

type Import = (usize, usize); // (u, v): file v imports file u

/// For each file, the files that import it.
fn users_of(files: usize, edges: &[Import]) -> Vec<Vec<usize>> {
    let mut users = vec![Vec::new(); files];
    for &(u, v) in edges {
        users[u].push(v);
    }
    users
}

/// Every file a change to `changed` can affect: the file itself and whatever imports it, through any
/// number of files.
fn reached_from(changed: usize, users: &[Vec<usize>]) -> Vec<bool> {
    let mut reached = vec![false; users.len()];
    reached[changed] = true;
    let mut waiting = vec![changed];
    while let Some(u) = waiting.pop() {
        for &v in &users[u] {
            if !reached[v] {
                reached[v] = true;
                waiting.push(v);
            }
        }
    }
    reached
}

/// The same walk over the edges the build has recorded, breadth first and shown: return which files the
/// change can affect as far as the build knows.
fn select(
    g: &TracedGraph,
    users: &[Vec<usize>],
    changed: usize,
    is_test: &[bool],
    worklist: &mut TracedQueue<usize>,
) -> Vec<bool> {
    let mut reached = vec![false; g.size()];
    reached[changed] = true;
    g.mark_node(changed, "pivot");
    worklist.push(changed);
    while !worklist.is_empty() {
        let u = worklist.pop();
        for &v in &users[u] {
            g.inspect(u, v);
            if reached[v] {
                continue;
            }
            reached[v] = true;
            g.mark_edge(u, v, "visited");
            g.mark_node(v, if is_test[v] { "path" } else { "visited" });
            worklist.push(v);
        }
    }
    reached
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Changed");
    t.legend("visited", "Can be affected");
    t.legend("path", "Test selected");
    t.legend("done", "Test skipped");
    t.legend("rejected", "Imported at run time: not in the build's graph");
    t.legend("target", "Skipped, but the change reaches it");
    let g = t.graph("files", &input["graph"]);
    let files = g.size();
    let changed = input["changed"].as_usize();
    let tests: Vec<usize> = input["tests"].as_array().iter().map(|test| test.as_usize()).collect();
    let seconds = input["seconds"].as_i64_vec();
    let mut is_test = vec![false; files];
    for k in 0..tests.len() {
        is_test[tests[k]] = true;
        g.set_value(tests[k], seconds[k]);
    }
    let mut unrecorded: Vec<Import> = Vec::new();
    for edge in input["unrecorded"].as_array() {
        unrecorded.push((edge[0].as_usize(), edge[1].as_usize()));
    }
    for &(u, v) in &unrecorded {
        g.mark_edge(u, v, "rejected");
        g.label_edge(u, v, "at run time");
    }
    let mut every_edge = Vec::new();
    let mut recorded = Vec::new();
    for edge in g.edges() {
        let found = (edge.u, edge.v);
        every_edge.push(found);
        if !unrecorded.contains(&found) {
            recorded.push(found);
        }
    }

    let mut worklist = t.queue_of::<usize>("worklist", "files");
    let reached = select(&g, &users_of(files, &recorded), changed, &is_test, &mut worklist);
    let mut selected = 0;
    let mut cost = 0;
    let mut total = 0;
    for k in 0..tests.len() {
        total += seconds[k];
        if reached[tests[k]] {
            selected += 1;
            cost += seconds[k];
        } else {
            g.mark_node(tests[k], "done");
        }
    }
    let count = tests.len().to_string();
    t.set("tests selected", format!("{selected} of {count}"));
    t.set("seconds to run", format!("{cost} of {total}"));

    let really = reached_from(changed, &users_of(files, &every_edge)); // what it can affect in fact
    let mut missed = Vec::new();
    for &test in &tests {
        if really[test] && !reached[test] {
            missed.push(test);
        }
    }
    let name = g.label(changed).to_string();
    if !missed.is_empty() {
        for &(u, v) in &unrecorded {
            if really[u] {
                g.mark_edge(u, v, "target");
            }
        }
        let mut names = String::new();
        for &test in &missed {
            g.mark_node(test, "target");
            if !names.is_empty() {
                names += ", ";
            }
            names += g.label(test);
        }
        t.note(format!(
            "The graph selects {selected} of {count} tests, {cost} of {total} seconds. But {name} also reaches \
             {names}, through an import made at run time that the graph does not have. That was skipped, and if the \
             change breaks it nobody is told"
        ));
    } else if selected == 0 {
        t.note(format!(
            "No test reaches {name}, so nothing is selected. That is a hole in the tests, not a sign that the change \
             is safe"
        ));
    } else if selected == tests.len() {
        t.note(format!(
            "Every test imports {name}, directly or through other files: all {count} are selected and nothing is saved"
        ));
    } else {
        t.note(format!(
            "{selected} of {count} tests can be affected by the change to {name}. Running only those takes {cost} of \
             {total} seconds"
        ));
    }
}
