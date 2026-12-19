//! Register allocation: work out where each temporary of a piece of straight-line code is live, then
//! fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
//! interference graph.

use algoviz::prelude::*;

/// The mark that stands for each register.
const REGISTER_STATES: [&str; 3] = ["path", "tree", "pivot"];

/// Temporaries start with a small letter. `return` is a keyword, and a name that ends with a bracket,
/// such as `f(`, is a function.
fn is_variable(token: &str) -> bool {
    token.as_bytes()[0].is_ascii_lowercase() && !token.ends_with('(') && token != "return"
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

fn has(set: i64, v: usize) -> bool {
    (set >> v & 1) != 0
}

/// Straight-line code over temporaries, and k registers to keep them in.
///
/// Every temporary is written before it is read. A temporary ends up in a register, or in None if it is
/// spilled to memory.
struct Allocator {
    t: Tracer,
    k: usize,
    names: Vec<String>,
    target: Vec<Option<usize>>, // the temporary each statement assigns
    uses: Vec<Vec<usize>>,      // the temporaries each statement reads
    lines: usize,
    count: usize,
    live_out: Vec<i64>,        // bit v is set when temporary v is needed after the statement
    start: Vec<Option<usize>>, // first and last statement that mentions each temporary
    end: Vec<Option<usize>>,
    live: TracedGrid,
    result: TracedGrid,
}

fn index_of(names: &[String], name: &str) -> usize {
    names.iter().position(|n| n == name).unwrap_or(names.len())
}

impl Allocator {
    /// Read the statements, number the temporaries in order of first assignment, and make the table that
    /// shows where each is live: one row for every statement, one column for every temporary.
    fn new(code: &Json, registers: i64, t: &Tracer) -> Allocator {
        if registers < 1 || registers > REGISTER_STATES.len() as i64 {
            panic!("the number of registers must be from 1 to {}", REGISTER_STATES.len());
        }
        let mut names: Vec<String> = Vec::new();
        let mut target = Vec::new();
        let mut uses = Vec::new();
        let mut labels = Vec::new();
        let mut number = 0;
        for statement in code.as_array() {
            let mut reads = Vec::new();
            let mut tokens = Vec::new();
            for item in statement["expr"].as_array() {
                let token = item.as_str();
                tokens.push(token.to_string());
                if is_variable(token) {
                    let v = index_of(&names, token);
                    if v == names.len() {
                        panic!("{token} is read before it is written");
                    }
                    if !reads.contains(&v) {
                        reads.push(v);
                    }
                }
            }
            uses.push(reads);
            let name = if statement.contains("def") { statement["def"].as_str().to_string() } else { String::new() };
            if !name.is_empty() && index_of(&names, &name) == names.len() {
                names.push(name.clone());
            }
            target.push(if name.is_empty() { None } else { Some(index_of(&names, &name)) });
            number += 1;
            let assigns = if name.is_empty() { String::new() } else { format!("{name} = ") };
            labels.push(format!("{number}: {assigns}{}", join(&tokens)));
        }
        let live = t.table("live", &labels, &names);
        let result = t.table("registers", &["linear scan", "colouring"], &names);
        let lines = target.len();
        let count = names.len();
        Allocator {
            t: t.clone(),
            k: registers as usize,
            names,
            target,
            uses,
            lines,
            count,
            live_out: vec![0; lines],
            start: vec![None; count],
            end: vec![None; count],
            live,
            result,
        }
    }

    /// Walk the code backwards. A temporary is live after a statement if a later statement reads it
    /// before any statement writes it again.
    fn liveness(&mut self) {
        let mut live: i64 = 0;
        for line in (0..self.lines).rev() {
            self.live_out[line] = live;
            for v in 0..self.count {
                if has(live, v) {
                    self.live.mark(line, v, "done");
                }
            }
            if let Some(d) = self.target[line] {
                live &= !(1 << d);
                self.live.set_text(line, d, "def");
            }
            for &v in &self.uses[line] {
                live |= 1 << v;
                self.live.set_text(line, v, if Some(v) == self.target[line] { "both" } else { "use" });
            }
        }
    }

    /// Each temporary's interval: from the first statement that mentions it to the last. Linear scan
    /// keeps no more than this, so it cannot see a gap in which the value is not needed. Returns the
    /// number of cells that lie in such a gap.
    fn intervals(&mut self) -> i64 {
        for line in 0..self.lines {
            let mut mentioned: Vec<Option<usize>> = self.uses[line].iter().map(|&v| Some(v)).collect();
            mentioned.push(self.target[line]);
            for v in mentioned.into_iter().flatten() {
                if self.start[v].is_none() {
                    self.start[v] = Some(line);
                }
                self.end[v] = Some(line);
            }
        }
        let mut holes = 0;
        for v in 0..self.count {
            for line in self.start[v].unwrap()..self.end[v].unwrap() {
                if !has(self.live_out[line], v) {
                    self.live.mark(line, v, "visited");
                    holes += 1;
                }
            }
        }
        holes
    }

    /// Take the intervals in order of their start. `active` holds the intervals that occupy a register
    /// now, in order of their end. An interval that starts when every register is taken forces a spill:
    /// of itself or of the active interval that ends last, whichever ends later.
    fn linear_scan(&mut self) -> Vec<Option<usize>> {
        let mut order: Vec<usize> = (0..self.count).collect();
        order.sort_by_key(|&v| self.start[v]);
        let mut reg: Vec<Option<usize>> = vec![None; self.count];
        let mut free = vec![true; self.k];
        let mut active: Vec<usize> = Vec::new();
        for v in order {
            while !active.is_empty() && self.end[active[0]] <= self.start[v] {
                free[reg[active[0]].unwrap()] = true; // its last use is here or earlier: the register is free
                active.remove(0);
            }
            if active.len() == self.k {
                let last = active[active.len() - 1];
                if self.end[last] > self.end[v] {
                    self.t.note(format!(
                        "No register is free for {}: {} is needed for longer, so it is spilled and {} takes its \
                         register",
                        self.names[v], self.names[last], self.names[v]
                    ));
                    reg[v] = reg[last];
                    reg[last] = None;
                    self.show(0, last, None);
                    active.pop();
                } else {
                    self.t.note(format!(
                        "No register is free for {}, and no active interval ends later than it does: {} is spilled",
                        self.names[v], self.names[v]
                    ));
                }
            } else {
                reg[v] = free.iter().position(|&f| f);
            }
            if let Some(r) = reg[v] {
                free[r] = false;
                let mut place = 0;
                while place < active.len() && self.end[active[place]] <= self.end[v] {
                    place += 1;
                }
                active.insert(place, v);
            }
            self.show(0, v, reg[v]);
            let mut held = String::new();
            for &u in &active {
                if !held.is_empty() {
                    held += " ";
                }
                held += &self.names[u];
            }
            self.t.set("active", held);
        }
        self.t.set("active", Json::Null);
        reg
    }

    /// The interference graph: two temporaries are joined when one is assigned while the other is live,
    /// so they cannot share a register.
    fn interference(&self) -> Json {
        let mut pairs: Vec<(usize, usize)> = Vec::new();
        for line in 0..self.lines {
            let Some(d) = self.target[line] else { continue };
            for v in 0..self.count {
                if v != d && has(self.live_out[line], v) {
                    let edge = (d.min(v), d.max(v));
                    if !pairs.contains(&edge) {
                        pairs.push(edge);
                    }
                }
            }
        }
        let nodes: Vec<Json> = self.names.iter().map(|name| Json::object(vec![("label", Json::from(name))])).collect();
        let edges: Vec<Json> = pairs.iter().map(|&(u, v)| Json::from(vec![u as i64, v as i64])).collect();
        Json::object(vec![
            ("directed", Json::from(false)),
            ("nodes", Json::Array(nodes)),
            ("edges", Json::Array(edges)),
        ])
    }

    /// Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
    /// neighbours get, a register will remain for it. If none is left, remove the one with the most
    /// neighbours and hope. Select: put them back in reverse order, each in the lowest register that none
    /// of its neighbours has; one that finds none is spilled.
    fn colour(&mut self, graph: &TracedGraph) -> Vec<Option<usize>> {
        let mut neighbours: Vec<Vec<usize>> = vec![Vec::new(); self.count];
        for edge in graph.edges() {
            neighbours[edge.u].push(edge.v);
            neighbours[edge.v].push(edge.u);
        }
        let mut degree = vec![0usize; self.count];
        for v in 0..self.count {
            degree[v] = neighbours[v].len();
            graph.set_value(v, degree[v]);
        }
        let mut removed = vec![false; self.count];
        let mut stack = self.t.stack_of::<usize>("stack", "interference");
        for _round in 0..self.count {
            let mut pick: Option<usize> = None;
            for v in 0..self.count {
                if !removed[v] && degree[v] < self.k {
                    pick = Some(v);
                    break;
                }
            }
            if pick.is_none() {
                for v in 0..self.count {
                    if !removed[v] && pick.is_none_or(|p| degree[v] > degree[p]) {
                        pick = Some(v);
                    }
                }
                graph.mark_node(pick.unwrap(), "frontier");
                self.t.note(format!(
                    "Every temporary left has as many neighbours as there are registers, or more: {} has the most, \
                     so it is removed in the hope that a register is left for it",
                    self.names[pick.unwrap()]
                ));
            }
            let pick = pick.unwrap();
            removed[pick] = true;
            stack.push(pick);
            graph.mark_node(pick, "rejected");
            for &u in &neighbours[pick] {
                if !removed[u] {
                    degree[u] -= 1;
                    graph.set_value(u, degree[u]);
                }
            }
        }
        let mut reg: Vec<Option<usize>> = vec![None; self.count];
        while !stack.is_empty() {
            let v = stack.pop();
            let mut taken = vec![false; self.k];
            for u in graph.neighbors(v) {
                if !removed[u]
                    && let Some(r) = reg[u]
                {
                    taken[r] = true;
                }
            }
            removed[v] = false;
            if let Some(spare) = taken.iter().position(|&x| !x) {
                reg[v] = Some(spare);
                graph.mark_node(v, REGISTER_STATES[spare]);
            } else {
                graph.mark_node(v, "target");
                self.t.note(format!(
                    "No register is left for {}: its neighbours hold every one, so it is spilled",
                    self.names[v]
                ));
            }
            self.show(1, v, reg[v]);
        }
        reg
    }

    /// Write where a temporary lives into the table of results.
    fn show(&mut self, row: usize, v: usize, reg: Option<usize>) {
        match reg {
            None => {
                self.result.set_text(row, v, "mem");
                self.result.mark(row, v, "target");
            }
            Some(r) => {
                self.result.set_text(row, v, &format!("r{}", r + 1));
                self.result.mark(row, v, REGISTER_STATES[r]);
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let k = input["registers"].as_i64();
    t.legend("done", "Live after this line");
    t.legend("visited", "In the interval, not live");
    t.legend("rejected", "Removed from the graph");
    t.legend("frontier", "May have to be spilled");
    t.legend("target", "Spilled to memory");
    for r in 0..k.clamp(0, REGISTER_STATES.len() as i64) {
        t.legend(REGISTER_STATES[r as usize], &format!("In register r{}", r + 1));
    }
    t.set("registers", k);
    let mut allocator = Allocator::new(&input["code"], k, t);
    allocator.liveness();
    let holes = allocator.intervals();
    if holes > 0 {
        t.note(
            "Some intervals have gaps in which the value is not needed. Linear scan keeps the register through the \
             gap; the interference graph does not join temporaries across it",
        );
    }
    let scan = allocator.linear_scan();
    let graph = t.graph("interference", &allocator.interference());
    let coloured = allocator.colour(&graph);
    t.set("spilled by linear scan", scan.iter().filter(|r| r.is_none()).count());
    t.set("spilled by colouring", coloured.iter().filter(|r| r.is_none()).count());
}
