//! Beam search: breadth-first search that keeps only the few most promising states at each level.

use algoviz::prelude::*;

/// Follow the parents back from the goal and mark the path found.
fn goal_path(
    graph: &TracedGraph,
    parent: &[Option<usize>],
    start: usize,
    goal: usize,
    level: i64,
    t: &Tracer,
) -> Vec<usize> {
    let mut path = vec![goal];
    while *path.last().expect("the path is never empty") != start {
        let last = *path.last().expect("the path is never empty");
        path.push(parent[last].expect("every state on the path but the start has a parent"));
    }
    path.reverse();
    for k in 0..path.len() {
        graph.mark_node(path[k], "path");
        if k > 0 {
            graph.mark_edge(path[k - 1], path[k], "path");
        }
    }
    t.note(format!("The goal entered the beam at level {}: a path of {} steps", level, path.len() - 1));
    path
}

/// Search outwards from `start` one level at a time, keeping at each level only the `width` states
/// that look closest to the goal by the estimate `guess`. Returns a path to the goal, or nothing if
/// the beam runs dry: the states that would have led there were dropped on the way.
fn beam_search(graph: &TracedGraph, guess: &[i64], start: usize, goal: usize, width: i64, t: &Tracer) -> Vec<usize> {
    let mut beam = t.queue_of::<usize>("beam", "map");
    let mut candidates = t.priority_queue_of::<usize>("candidates", "map");
    let mut seen = vec![false; graph.size()];
    let mut parent: Vec<Option<usize>> = vec![None; graph.size()];
    seen[start] = true;
    beam.push(start);
    graph.mark_node(start, "active");
    let mut level = 0;
    if start == goal {
        return goal_path(graph, &parent, start, goal, level, t);
    }
    while !beam.is_empty() {
        level += 1;
        t.set("level", level);
        // Every state in the beam proposes the states one step on that have not been seen before.
        while !beam.is_empty() {
            let u = beam.pop();
            graph.mark_node(u, "visited");
            for v in graph.neighbors(u) {
                if !seen[v] {
                    seen[v] = true;
                    parent[v] = Some(u);
                    candidates.push(v, guess[v]);
                    graph.mark_node(v, "frontier");
                }
            }
        }
        // Only the best `width` of them go on; the rest are dropped for good.
        let mut kept = 0;
        while !candidates.is_empty() {
            let v = candidates.pop();
            if kept < width {
                kept += 1;
                beam.push(v);
                graph.mark_node(v, "active");
                graph.mark_edge(parent[v].expect("a candidate has a parent"), v, "tree");
                if v == goal {
                    return goal_path(graph, &parent, start, goal, level, t);
                }
            } else {
                graph.mark_node(v, "rejected");
            }
        }
    }
    t.note(format!(
        "The beam is empty after {level} levels: every way to the goal went through a state that was dropped"
    ));
    Vec::new()
}

pub fn run(input: &Json, t: &Tracer) {
    let graph = t.graph("map", &input["map"]);
    let guess = input["guess"].as_i64_vec();
    for node in 0..graph.size() {
        graph.set_value(node, guess[node]);
    }
    let goal = input["goal"].as_usize();
    graph.mark_node(goal, "target");
    beam_search(&graph, &guess, input["start"].as_usize(), goal, input["width"].as_i64(), t);
}
