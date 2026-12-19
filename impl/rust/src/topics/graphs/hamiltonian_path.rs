//! Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.

use algoviz::prelude::*;

/// The path built so far, kept on a stack, and which nodes it already visits.
struct Search<'a> {
    g: &'a TracedGraph,
    cycle: bool, // whether the path must also close up into a cycle
    stack: TracedStack<usize>,
    path: Vec<usize>,
    on_path: Vec<bool>,
}

impl<'a> Search<'a> {
    fn new(g: &'a TracedGraph, t: &Tracer, cycle: bool) -> Search<'a> {
        Search { g, cycle, stack: t.stack_of("path", "g"), path: Vec::new(), on_path: vec![false; g.size()] }
    }

    /// Add u to the path and try to finish it from there. If that fails, take u off again and return false.
    fn extend(&mut self, u: usize) -> bool {
        if let Some(&last) = self.path.last() {
            self.g.mark_edge(last, u, "path");
        }
        self.path.push(u);
        self.on_path[u] = true;
        self.stack.push(u);
        self.g.mark_node(u, if self.path.len() == 1 { "pivot" } else { "path" });

        if self.path.len() == self.g.size() {
            if !self.cycle {
                return true;
            }
            for v in self.g.neighbors(u) {
                if v == self.path[0] {
                    self.g.mark_edge(u, v, "path"); // the edge back to the start closes the cycle
                    return true;
                }
            }
        } else {
            for v in self.g.neighbors(u) {
                if !self.on_path[v] && self.extend(v) {
                    return true;
                }
            }
        }

        // A dead end: no way on from u reaches every node. Step back.
        self.stack.pop();
        self.on_path[u] = false;
        self.path.pop();
        self.g.mark_node(u, "idle");
        if let Some(&last) = self.path.last() {
            self.g.mark_edge(last, u, "idle");
        }
        false
    }
}

/// Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or nothing if there is none.
fn hamiltonian_path(g: &TracedGraph, t: &Tracer, cycle: bool) -> Vec<usize> {
    let mut search = Search::new(g, t, cycle);
    // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
    let starts = if cycle { 1 } else { g.size() };
    for start in 0..starts {
        if search.extend(start) {
            for &u in &search.path {
                g.mark_node(u, "done");
            }
            t.set("length", search.path.len());
            return search.path;
        }
    }
    t.note(format!("Every start has been tried: there is no Hamiltonian {}", if cycle { "cycle" } else { "path" }));
    Vec::new()
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    hamiltonian_path(&g, t, input["cycle"].as_bool());
}
