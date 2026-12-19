//! SSA construction: find which block dominates which, place a phi function wherever two definitions of
//! a variable can meet, and rename so that every name is assigned exactly once.

use algoviz::prelude::*;

/// Variables start with a small letter. `if` and `return` are keywords, and a name that ends with a
/// bracket, such as `f(`, is a function.
fn is_variable(token: &str) -> bool {
    let first = token.as_bytes()[0];
    first.is_ascii_lowercase() && !token.ends_with('(') && token != "if" && token != "return"
}

/// Tokens as source text: spaces between them, except inside the brackets of a call.
fn join(tokens: &[String]) -> String {
    let mut text = String::new();
    for k in 0..tokens.len() {
        if k > 0 && !tokens[k - 1].ends_with('(') && tokens[k] != ")" && tokens[k] != "," {
            text += " ";
        }
        text += &tokens[k];
    }
    text
}

/// An assignment (target is not empty), a branch or a return.
#[derive(Clone)]
struct Statement {
    target: String,
    tokens: Vec<String>,
}

/// A phi function at the top of a block: one argument for each predecessor of the block.
struct Phi {
    variable: usize,
    target: String,
    arguments: Vec<String>,
    row: usize, // its row in the table of code
}

fn has(set: i64, b: usize) -> bool {
    (set >> b & 1) != 0
}

fn count(set: i64) -> u32 {
    set.count_ones()
}

/// A control-flow graph whose block 0 is the entry, and the statements of each block.
///
/// A set of blocks is one integer with bit b set when block b is in it.
struct SsaBuilder<'a> {
    graph: &'a TracedGraph,
    t: &'a Tracer,
    n: usize,
    successors: Vec<Vec<usize>>,
    predecessors: Vec<Vec<usize>>,
    blocks: Vec<Vec<Statement>>,
    variables: Vec<String>,
    first_row: Vec<usize>, // the row of each block's first statement in the table of code
    dom: Vec<i64>,
    idom: Vec<i64>,
    frontier: Vec<i64>,
    phis: Vec<Vec<Phi>>,
    renamed: Vec<Vec<String>>, // the statements of each block in SSA form
    counter: Vec<i64>,
    stack: Vec<Vec<i64>>,
    code: Option<TracedGrid>,
}

impl<'a> SsaBuilder<'a> {
    fn new(graph: &'a TracedGraph, blocks: &Json, t: &'a Tracer) -> SsaBuilder<'a> {
        let n = graph.size();
        let mut builder = SsaBuilder {
            graph,
            t,
            n,
            successors: vec![Vec::new(); n],
            predecessors: vec![Vec::new(); n],
            blocks: Vec::new(),
            variables: Vec::new(),
            first_row: Vec::new(),
            dom: vec![0; n],
            idom: vec![-1; n],
            frontier: vec![0; n],
            phis: (0..n).map(|_| Vec::new()).collect(),
            renamed: vec![Vec::new(); n],
            counter: Vec::new(),
            stack: Vec::new(),
            code: None,
        };
        builder.code = Some(builder.make_table(blocks));
        builder.counter = vec![0; builder.variables.len()];
        builder.stack = vec![vec![0]; builder.variables.len()]; // version 0 is the value a variable has on entry
        builder
    }

    fn code(&mut self) -> &mut TracedGrid {
        self.code.as_mut().unwrap()
    }

    /// dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
    ///
    /// The entry is dominated only by itself. Every other block starts with all blocks and is cut down
    /// to itself plus what all its predecessors agree on, until a whole pass changes nothing.
    fn dominators(&mut self) -> i64 {
        let graph = self.graph;
        let everything: i64 = (1 << self.n) - 1;
        for b in 0..self.n {
            self.dom[b] = if b == 0 { 1 } else { everything };
            self.t.set(format!("dom {}", graph.label(b)), self.names(self.dom[b]));
        }
        let mut passes = 0;
        let mut changed = true;
        while changed {
            changed = false;
            passes += 1;
            self.t.set("pass", passes);
            for b in 1..self.n {
                graph.mark_node(b, "active");
                let mut agreed = everything;
                for &p in &self.predecessors[b] {
                    graph.inspect(p, b);
                    agreed &= self.dom[p];
                }
                agreed |= 1 << b;
                if agreed != self.dom[b] {
                    self.dom[b] = agreed;
                    self.t.set(format!("dom {}", graph.label(b)), self.names(agreed));
                    changed = true;
                }
                graph.mark_node(b, "idle");
            }
        }
        self.t.set("pass", Json::Null);
        passes
    }

    /// idom[b], the closest block that dominates b and is not b. These links form a tree with the entry
    /// at its root.
    ///
    /// The dominators of a block lie on one chain from the entry, so the closest is the one with the
    /// most dominators of its own.
    fn immediate_dominators(&mut self) {
        let graph = self.graph;
        for b in 1..self.n {
            let mut best: Option<usize> = None;
            for d in 0..self.n {
                if d != b && has(self.dom[b], d) && best.is_none_or(|best| count(self.dom[d]) > count(self.dom[best])) {
                    best = Some(d);
                }
            }
            self.idom[b] = best.map_or(-1, |d| d as i64);
        }
        for b in 0..self.n {
            self.t.set(format!("dom {}", graph.label(b)), Json::Null);
        }
        for b in 1..self.n {
            self.t.set(format!("idom {}", graph.label(b)), graph.label(self.idom[b]));
        }
    }

    /// frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
    /// dominates, but b does not strictly dominate the block itself.
    ///
    /// For each block with several predecessors, climb the idom links from each predecessor and stop
    /// at the block's own immediate dominator: every block passed has it in its frontier.
    fn frontiers(&mut self) {
        let graph = self.graph;
        for b in 0..self.n {
            if self.predecessors[b].len() < 2 {
                continue;
            }
            for k in 0..self.predecessors[b].len() {
                let p = self.predecessors[b][k];
                graph.inspect(p, b);
                let mut runner = p as i64;
                while runner != self.idom[b] {
                    let r = runner as usize;
                    if !has(self.frontier[r], b) {
                        self.frontier[r] |= 1 << b;
                        self.t.set(format!("DF {}", graph.label(r)), self.names(self.frontier[r]));
                    }
                    runner = self.idom[r];
                }
            }
        }
    }

    /// Give a variable a phi at every block in the dominance frontier of a block that assigns it. The
    /// phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
    fn place_phis(&mut self) -> i64 {
        let graph = self.graph;
        let mut placed = 0;
        for v in 0..self.variables.len() {
            let name = self.variables[v].clone();
            let mut work = Vec::new();
            for b in 0..self.n {
                let assigns = self.blocks[b].iter().any(|s| s.target == name);
                if assigns {
                    work.push(b);
                }
            }
            if work.is_empty() {
                continue;
            }
            self.t.set("variable", name.as_str());
            let mut queued = vec![false; self.n];
            for &b in &work {
                queued[b] = true;
                graph.mark_node(b, "done");
            }
            let mut has_phi = vec![false; self.n];
            let mut found = 0;
            let mut next = 0;
            while next < work.len() {
                let b = work[next];
                for d in 0..self.n {
                    if has(self.frontier[b], d) && !has_phi[d] {
                        has_phi[d] = true;
                        let mut phi = Phi {
                            variable: v,
                            target: String::new(),
                            arguments: vec![String::new(); self.predecessors[d].len()],
                            row: 0,
                        };
                        found += 1;
                        graph.mark_node(d, "target");
                        phi.row = self.code().add_labelled_row(&format!("{}: {name} = phi", graph.label(d)));
                        self.code().mark(phi.row, 0, "target");
                        self.phis[d].push(phi);
                        self.t.note(format!(
                            "Phi for {name} at {}: it is in the dominance frontier of {}, which assigns {name}",
                            graph.label(d),
                            graph.label(b)
                        ));
                        if !queued[d] {
                            queued[d] = true;
                            work.push(d);
                        }
                    }
                }
                next += 1;
            }
            if found == 0 {
                self.t.note(format!("No phi for {name}: the blocks that assign it have empty dominance frontiers"));
            }
            for b in 0..self.n {
                if queued[b] {
                    graph.mark_node(b, "idle");
                }
            }
            placed += found;
        }
        self.t.set("variable", Json::Null);
        placed
    }

    /// Rename block b, tell the phis of its successors which name arrives from b, rename the blocks b
    /// immediately dominates, and then forget the names b introduced. Called on the entry, this walks
    /// the whole dominator tree.
    fn rename(&mut self, b: usize) {
        let graph = self.graph;
        graph.mark_node(b, "active");
        let mut pushed = Vec::new();
        for k in 0..self.phis[b].len() {
            let variable = self.phis[b][k].variable;
            let target = self.fresh(variable);
            self.phis[b][k].target = target.clone();
            pushed.push(variable);
            let row = self.phis[b][k].row;
            self.code().set_text(row, 0, &target);
        }
        for k in 0..self.blocks[b].len() {
            let statement = self.blocks[b][k].clone();
            let row = self.first_row[b] + k;
            let mut tokens: Vec<String> = Vec::new();
            let mut reads = 0;
            for token in &statement.tokens {
                if is_variable(token) {
                    let name = self.current(self.index_of(token));
                    tokens.push(name.clone());
                    reads += 1;
                    self.code().set_text(row, reads, &name);
                } else {
                    tokens.push(token.clone());
                }
            }
            let mut text = join(&tokens);
            if !statement.target.is_empty() {
                let v = self.index_of(&statement.target);
                let name = self.fresh(v);
                pushed.push(v);
                self.code().set_text(row, 0, &name);
                text = format!("{name} = {text}");
            }
            self.renamed[b].push(text.clone());
            self.t.set("in SSA form", text);
        }
        for k in 0..self.successors[b].len() {
            let s = self.successors[b][k];
            let position = self.predecessors[s].iter().position(|&p| p == b).unwrap();
            if !self.phis[s].is_empty() {
                graph.inspect(b, s);
            }
            for j in 0..self.phis[s].len() {
                let argument = self.current(self.phis[s][j].variable);
                self.phis[s][j].arguments[position] = argument.clone();
                let row = self.phis[s][j].row;
                self.code().set_text(row, 1 + position, &argument);
            }
        }
        for child in 1..self.n {
            if self.idom[child] == b as i64 {
                self.rename(child);
            }
        }
        for &v in pushed.iter().rev() {
            self.stack[v].pop();
        }
        graph.mark_node(b, "visited");
    }

    /// Run every step. Returns the number of phi functions placed.
    fn build(&mut self) -> i64 {
        self.dominators();
        self.immediate_dominators();
        self.frontiers();
        let placed = self.place_phis();
        self.rename(0);
        self.t.set("in SSA form", Json::Null);
        placed
    }

    /// Read the edges and the statements, check the graph, and make the table of code: one row for
    /// every statement, a column for the name it defines and one for each name it reads.
    fn make_table(&mut self, blocks: &Json) -> TracedGrid {
        let graph = self.graph;
        for edge in graph.edges() {
            self.successors[edge.u].push(edge.v);
            self.predecessors[edge.v].push(edge.u);
        }
        if !self.predecessors[0].is_empty() {
            panic!("the entry block must have no predecessor");
        }
        let mut seen = vec![false; self.n];
        seen[0] = true;
        let mut stack = vec![0];
        while let Some(u) = stack.pop() {
            for &v in &self.successors[u] {
                if !seen[v] {
                    seen[v] = true;
                    stack.push(v);
                }
            }
        }
        if seen.contains(&false) {
            panic!("every block must be reachable from the entry");
        }
        let mut labels: Vec<String> = Vec::new();
        let mut widest = 1; // the most names one statement reads, or one phi merges
        for b in 0..self.n {
            self.first_row.push(labels.len());
            widest = widest.max(self.predecessors[b].len());
            self.blocks.push(Vec::new());
            for item in blocks[b].as_array() {
                let target = if item.contains("def") { item["def"].as_str().to_string() } else { String::new() };
                let mut statement = Statement { target, tokens: Vec::new() };
                let mut names = vec![statement.target.clone()];
                for token in item["expr"].as_array() {
                    statement.tokens.push(token.as_str().to_string());
                    if is_variable(token.as_str()) {
                        names.push(token.as_str().to_string());
                    }
                }
                widest = widest.max(names.len() - 1);
                for name in &names {
                    if !name.is_empty() && !self.variables.contains(name) {
                        self.variables.push(name.clone()); // in order of first appearance
                    }
                }
                let text = if statement.target.is_empty() {
                    join(&statement.tokens)
                } else {
                    format!("{} = {}", statement.target, join(&statement.tokens))
                };
                labels.push(format!("{}: {text}", graph.label(b)));
                self.blocks[b].push(statement);
            }
        }
        let mut columns = vec!["defines".to_string()];
        for k in 0..widest {
            columns.push(format!("arg {}", k + 1));
        }
        self.t.table("code", &labels, &columns)
    }

    /// The labels of a set of blocks.
    fn names(&self, blocks: i64) -> String {
        let mut text = String::new();
        for b in 0..self.n {
            if has(blocks, b) {
                if !text.is_empty() {
                    text += " ";
                }
                text += self.graph.label(b);
            }
        }
        text
    }

    fn index_of(&self, name: &str) -> usize {
        self.variables.iter().position(|v| v == name).unwrap_or(self.variables.len())
    }

    /// The name that variable v goes by at this point of the walk.
    fn current(&self, v: usize) -> String {
        format!("{}{}", self.variables[v], self.stack[v][self.stack[v].len() - 1])
    }

    /// A new name for variable v, which is from now on the current one.
    fn fresh(&mut self, v: usize) -> String {
        self.counter[v] += 1;
        self.stack[v].push(self.counter[v]);
        self.current(v)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Assigns the variable");
    t.legend("target", "Gets a phi");
    t.legend("visited", "Renamed");
    t.legend("active", "Being renamed");
    let graph = t.graph("cfg", &input["cfg"]);
    let mut builder = SsaBuilder::new(&graph, &input["blocks"], t);
    let placed = builder.build();
    if placed == 0 {
        t.note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once");
    } else {
        t.note(format!(
            "{placed} phi function{} placed: every name is now assigned exactly once",
            if placed == 1 { "" } else { "s" }
        ));
    }
}
