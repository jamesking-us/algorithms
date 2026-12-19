//! IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.

use algoviz::prelude::*;

/// Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound.
struct BoundedSearch<'a> {
    path: Vec<usize>,        // filled in backwards once the goal is found
    next_bound: Option<i64>, // the smallest f that went over the bound in this round
    expanded: i64,
    route_cost: i64, // what the route found costs
    g: &'a TracedGraph,
    t: &'a Tracer,
    estimate: &'a TracedGrid, // one row: the estimated cost from each node to the goal
    goal: usize,
    on_path: Vec<bool>,
    touched: Vec<usize>, // the nodes shown in this round
}

impl<'a> BoundedSearch<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, estimate: &'a TracedGrid, goal: usize) -> BoundedSearch<'a> {
        BoundedSearch {
            path: Vec::new(),
            next_bound: None,
            expanded: 0,
            route_cost: 0,
            g,
            t,
            estimate,
            goal,
            on_path: vec![false; g.size()],
            touched: Vec::new(),
        }
    }

    /// Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal.
    fn search(&mut self, u: usize, cost: i64, bound: i64) -> bool {
        let g = self.g;
        let h = self.estimate.get(0, u);
        let f = cost + h;
        g.set_value(u, f);
        if !self.touched.contains(&u) {
            self.touched.push(u);
        }
        if f > bound {
            g.mark_node(u, "rejected"); // over the bound: this round goes no further here
            if self.next_bound.is_none_or(|next| f < next) {
                self.next_bound = Some(f);
                self.t.set("next bound", f);
            }
            return false;
        }
        if u == self.goal {
            self.path.push(u);
            self.route_cost = cost;
            return true;
        }

        g.mark_node(u, "active");
        self.on_path[u] = true;
        self.expanded += 1;
        for v in g.neighbors(u) {
            if !self.on_path[v] {
                g.mark_edge(u, v, "tree");
                if self.search(v, cost + g.weight(u, v) as i64, bound) {
                    self.path.push(u);
                    return true;
                }
                g.mark_edge(u, v, "idle");
            }
        }
        self.on_path[u] = false;
        g.mark_node(u, "visited");
        false
    }

    /// Wipe this round's numbers and marks before the next round starts again from the source.
    fn clear(&mut self) {
        for &u in &self.touched {
            self.g.clear_value(u);
            self.g.mark_node(u, if u == self.goal { "target" } else { "idle" });
        }
        self.touched.clear();
    }
}

#[allow(dead_code)]
struct Result {
    path: Vec<usize>,
    rounds: i64,
    expanded: i64,
}

/// Return the nodes of a cheapest path from source to goal (empty if there is none),
/// the number of rounds, and the number of node expansions over all rounds.
fn ida_star(g: &TracedGraph, t: &Tracer, estimate: &TracedGrid, source: usize, goal: usize) -> Result {
    let mut search = BoundedSearch::new(g, t, estimate, goal);
    g.mark_node(goal, "target");
    let mut bound = estimate.get(0, source);
    let mut rounds = 0;
    loop {
        rounds += 1;
        t.set("round", rounds);
        t.set("bound", bound);
        search.next_bound = None;
        t.set("next bound", Json::Null);
        let found = search.search(source, 0, bound);
        t.set("expanded", search.expanded);
        if found {
            let path: Vec<usize> = search.path.iter().rev().copied().collect();
            for k in 0..path.len() {
                g.mark_node(path[k], "path");
                if k > 0 {
                    g.mark_edge(path[k - 1], path[k], "path");
                }
            }
            t.set("route cost", search.route_cost);
            return Result { path, rounds, expanded: search.expanded };
        }
        let Some(next_bound) = search.next_bound else {
            t.note("Nothing went over the bound, so every route has been tried: there is no route to the goal");
            return Result { path: Vec::new(), rounds, expanded: search.expanded };
        };
        search.clear();
        bound = next_bound;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    let estimate = t.grid("estimate", &input["estimate"]);
    ida_star(&g, t, &estimate, input["source"].as_usize(), input["goal"].as_usize());
}
