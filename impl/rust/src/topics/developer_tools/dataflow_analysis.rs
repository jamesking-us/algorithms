//! Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
//! assignments made earlier may still be in force when control arrives there, by passing sets along the
//! edges until nothing changes.

use algoviz::prelude::*;

/// Whether definition d is in a set. A set of definitions is one integer with bit d set when d is in it.
fn has(set: i64, d: usize) -> bool {
    (set >> d & 1) != 0
}

/// Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
///
/// gen[b] holds the definitions block b makes that are still in force at its end;
/// kill[b] holds every other definition of a variable that b assigns.
struct ReachingDefinitions<'a> {
    graph: &'a TracedGraph,
    t: &'a Tracer,
    count: usize,
    name: Vec<String>,
    variable: Vec<String>,
    gen_: Vec<i64>,
    kill: Vec<i64>,
    predecessors: Vec<Vec<usize>>,
    into: Vec<i64>, // IN: the definitions that may reach the start of each block
    out: Vec<i64>,  // OUT: those that may reach its end
    table: TracedGrid,
}

impl<'a> ReachingDefinitions<'a> {
    fn new(graph: &'a TracedGraph, definitions: &Json, t: &'a Tracer) -> ReachingDefinitions<'a> {
        let blocks = graph.size();
        let table = Self::make_table(graph, definitions, t);
        let mut rd = ReachingDefinitions {
            graph,
            t,
            count: definitions.len(),
            name: Vec::new(),
            variable: Vec::new(),
            gen_: vec![0; blocks],
            kill: vec![0; blocks],
            predecessors: vec![Vec::new(); blocks],
            into: vec![0; blocks],
            out: vec![0; blocks],
            table,
        };
        let count = rd.count;
        let mut home = Vec::new(); // the block each definition is in
        for d in 0..count {
            rd.name.push(format!("d{}", d + 1));
            rd.variable.push(definitions[d]["variable"].as_str().to_string());
            home.push(definitions[d]["block"].as_usize());
        }
        for d in 0..count {
            let block = home[d];
            for other in 0..count {
                if other != d && rd.variable[other] == rd.variable[d] {
                    if home[other] != block {
                        rd.kill[block] |= 1 << other;
                    } else if other < d {
                        rd.gen_[block] &= !(1 << other); // overwritten later in the same block
                    }
                }
            }
            rd.gen_[block] |= 1 << d;
        }
        for edge in graph.edges() {
            rd.predecessors[edge.v].push(edge.u);
        }
        for block in 0..blocks {
            for d in 0..count {
                if has(rd.gen_[block], d) {
                    rd.table.set_text(2 * block + 1, d, "gen");
                } else if has(rd.kill[block], d) {
                    rd.table.set_text(2 * block + 1, d, "kill");
                    rd.table.mark(2 * block + 1, d, "rejected");
                }
            }
        }
        rd
    }

    /// Process blocks from a worklist until no set changes. Returns how many times a block was processed.
    ///
    /// IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] & ~kill[b]). When OUT[b]
    /// grows, every successor of b has to be looked at again.
    fn analyse(&mut self) -> i64 {
        let graph = self.graph;
        let mut worklist = self.t.queue_of::<usize>("worklist", "cfg");
        let mut queued = vec![true; graph.size()];
        let mut seen = vec![false; graph.size()];
        for block in 0..graph.size() {
            worklist.push(block);
        }
        let mut processed = 0;
        while !worklist.is_empty() {
            let block = worklist.pop();
            queued[block] = false;
            processed += 1;
            self.t.set("blocks processed", processed);
            if seen[block] {
                self.t.note(format!(
                    "{} again: the OUT set of a block that leads here has grown since it was last processed",
                    graph.label(block)
                ));
            }
            seen[block] = true;
            graph.mark_node(block, "active");

            let mut arriving = 0;
            for &predecessor in &self.predecessors[block] {
                graph.inspect(predecessor, block);
                arriving |= self.out[predecessor];
            }
            self.show(2 * block, self.into[block], arriving);
            self.into[block] = arriving;

            let leaving = self.gen_[block] | (arriving & !self.kill[block]);
            if leaving != self.out[block] {
                self.show(2 * block + 1, self.out[block], leaving);
                self.out[block] = leaving;
                for successor in graph.neighbors(block) {
                    if !queued[successor] {
                        queued[successor] = true;
                        worklist.push(successor);
                    }
                }
            }
            graph.mark_node(block, "visited");
        }
        processed
    }

    /// Which definitions of each variable may reach the start of a block, in words.
    fn describe(&self, block: usize) -> String {
        let mut parts = String::new();
        let mut listed = vec![false; self.count];
        for d in 0..self.count {
            if listed[d] {
                continue;
            }
            let mut names = String::new();
            for other in d..self.count {
                if self.variable[other] == self.variable[d] {
                    listed[other] = true;
                    if has(self.into[block], other) {
                        if !names.is_empty() {
                            names += " or ";
                        }
                        names += &self.name[other];
                    }
                }
            }
            if !parts.is_empty() {
                parts += "; ";
            }
            if names.is_empty() {
                parts += &format!("no definition of {}", self.variable[d]);
            } else {
                parts += &format!("{} from {names}", self.variable[d]);
            }
        }
        format!("At the start of {}: {parts}", self.graph.label(block))
    }

    /// One row for the IN set and one for the OUT set of every block; one column for every definition.
    fn make_table(graph: &TracedGraph, definitions: &Json, t: &Tracer) -> TracedGrid {
        let mut rows = Vec::new();
        for block in 0..graph.size() {
            rows.push(format!("IN {}", graph.label(block)));
            rows.push(format!("OUT {}", graph.label(block)));
        }
        let mut columns = Vec::new();
        for d in 0..definitions.len() {
            columns.push(format!("d{}: {}", d + 1, definitions[d]["text"].as_str()));
        }
        t.table("sets", &rows, &columns)
    }

    /// Mark the definitions that have just joined a set.
    fn show(&self, row: usize, before: i64, after: i64) {
        for d in 0..self.count {
            if has(after, d) && !has(before, d) {
                self.table.mark(row, d, "done");
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "In the set");
    t.legend("rejected", "Killed by this block");
    let graph = t.graph("cfg", &input["cfg"]);
    let mut analysis = ReachingDefinitions::new(&graph, &input["definitions"], t);
    analysis.analyse();
    t.note(analysis.describe(graph.size() - 1));
}
