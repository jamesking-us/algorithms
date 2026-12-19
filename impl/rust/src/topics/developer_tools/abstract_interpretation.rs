//! Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
//! ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
//! the ranges to prove that an array index stays in bounds.

use algoviz::prelude::*;

const INF: i64 = 1_000_000_000; // a bound this large stands for infinity

/// A state holds lo and hi for each variable in turn.
type State = Vec<i64>;

/// A bound as text.
fn bound(value: i64) -> String {
    if value >= INF {
        return "∞".to_string();
    }
    if value <= -INF {
        return "-∞".to_string();
    }
    value.to_string()
}

fn interval(lo: i64, hi: i64) -> String {
    format!("[{}, {}]", bound(lo), bound(hi))
}

fn clamp(value: i64) -> i64 {
    (-INF).max(INF.min(value))
}

/// The smallest state that covers both.
fn join(a: &State, b: &State) -> State {
    let mut out = State::new();
    for k in (0..a.len()).step_by(2) {
        out.push(a[k].min(b[k]));
        out.push(a[k + 1].max(b[k + 1]));
    }
    out
}

/// A bound that has moved since last time is not followed step by step: it jumps to infinity.
fn widen(old: &State, now: &State) -> State {
    let mut out = State::new();
    for k in (0..old.len()).step_by(2) {
        out.push(if now[k] >= old[k] { old[k] } else { -INF });
        out.push(if now[k + 1] <= old[k + 1] { old[k + 1] } else { INF });
    }
    out
}

/// Take back what widening gave away: an infinite bound is replaced by the recomputed one.
fn narrow(old: &State, now: &State) -> State {
    let mut out = State::new();
    for k in (0..old.len()).step_by(2) {
        out.push(if old[k] == -INF { now[k] } else { old[k] });
        out.push(if old[k + 1] == INF { now[k + 1] } else { old[k + 1] });
    }
    out
}

/// An assignment `target = tokens`, where the tokens are one operand or `operand + operand` or
/// `operand - operand`, or an access a[target] to the array when there are no tokens.
struct Statement {
    access: bool,
    target: String,
    tokens: Vec<String>,
}

/// A condition `variable comparison constant` on an edge. An edge that is always taken has none.
struct Guard {
    present: bool,
    variable: String,
    comparison: String,
    constant: i64,
}

/// A control-flow graph whose block 0 is the entry, the statements of each block and a guard on each
/// edge. The state on entry to a block is missing while no path is known to reach it.
struct IntervalAnalysis<'a> {
    graph: &'a TracedGraph,
    t: &'a Tracer,
    n: usize,
    length: i64,
    widening: bool,
    max_visits: i64,
    blocks: Vec<Vec<Statement>>,
    guards: Vec<Guard>,
    edges: Vec<(usize, usize)>,
    variables: Vec<String>,
    widen_at: Vec<bool>,
    entry_row: Vec<usize>,
    shown: Vec<Vec<Option<i64>>>,
    table: Option<TracedGrid>,
    into: Vec<Option<State>>,
    visits: i64,
}

impl<'a> IntervalAnalysis<'a> {
    fn new(graph: &'a TracedGraph, input: &Json, t: &'a Tracer) -> IntervalAnalysis<'a> {
        let n = graph.size();
        let mut analysis = IntervalAnalysis {
            graph,
            t,
            n,
            length: input["length"].as_i64(),
            widening: input["widening"].as_bool(),
            max_visits: input["max_visits"].as_i64(),
            blocks: Vec::new(),
            guards: Vec::new(),
            edges: Vec::new(),
            variables: Vec::new(),
            widen_at: Vec::new(),
            entry_row: Vec::new(),
            shown: Vec::new(),
            table: None,
            into: vec![None; n],
            visits: 0,
        };
        analysis.table = Some(analysis.make_table(input));
        analysis
    }

    fn table(&mut self) -> &mut TracedGrid {
        self.table.as_mut().unwrap()
    }

    /// Push states along the edges until none changes. Returns false if that took more than the allowed
    /// number of block visits, in which case the states are not yet safe to use.
    fn analyse(&mut self) -> bool {
        let graph = self.graph;
        let mut top = State::new(); // nothing is known about any variable on entry
        for _ in 0..self.variables.len() {
            top.push(-INF);
            top.push(INF);
        }
        self.into[0] = Some(top);
        self.show_entry(0);
        let mut worklist = self.t.queue_of::<usize>("worklist", "cfg");
        let mut queued = vec![false; self.n];
        worklist.push(0);
        queued[0] = true;
        while !worklist.is_empty() {
            if self.visits == self.max_visits {
                return false;
            }
            let b = worklist.pop();
            queued[b] = false;
            self.visits += 1;
            self.t.set("block visits", self.visits);
            graph.mark_node(b, "active");
            let start = self.into[b].clone().unwrap();
            let out = self.transfer(b, start, true);
            for k in 0..self.edges.len() {
                if self.edges[k].0 != b {
                    continue;
                }
                let s = self.edges[k].1;
                let Some(arriving) = self.refine(&out, &self.guards[k]) else {
                    continue; // the guard cannot hold: nothing flows along this edge
                };
                let mut merged = match &self.into[s] {
                    Some(old) => join(old, &arriving),
                    None => arriving,
                };
                if self.widening
                    && self.widen_at[s]
                    && let Some(old) = &self.into[s]
                {
                    let widened = widen(old, &merged);
                    if widened != merged {
                        self.t.note(format!(
                            "{} at the loop header {}: widening sends the moving bound to infinity instead of \
                             following it",
                            self.describe(old, &merged),
                            graph.label(s)
                        ));
                    }
                    merged = widened;
                }
                if self.into[s].as_ref() != Some(&merged) {
                    self.into[s] = Some(merged);
                    self.show_entry(s);
                    if !queued[s] {
                        queued[s] = true;
                        worklist.push(s);
                    }
                }
            }
            graph.mark_node(b, "visited");
        }
        true
    }

    /// Recompute the entry state of every block once from its predecessors, in block order, and let the
    /// result replace infinite bounds. Returns how many blocks improved.
    fn narrowing_pass(&mut self) -> i64 {
        let graph = self.graph;
        let mut improved = 0;
        for b in 1..self.n {
            let Some(current) = self.into[b].clone() else {
                continue;
            };
            let mut recomputed: Option<State> = None;
            for k in 0..self.edges.len() {
                let p = self.edges[k].0;
                if self.edges[k].1 == b
                    && let Some(from) = self.into[p].clone()
                {
                    let leaving = self.transfer(p, from, false);
                    if let Some(arriving) = self.refine(&leaving, &self.guards[k]) {
                        recomputed = Some(match recomputed {
                            Some(so_far) => join(&so_far, &arriving),
                            None => arriving,
                        });
                    }
                }
            }
            let Some(recomputed) = recomputed else {
                continue;
            };
            let narrowed = narrow(&current, &recomputed);
            if narrowed != current {
                improved += 1;
                graph.mark_node(b, "active");
                self.into[b] = Some(narrowed);
                self.show_entry(b);
                graph.mark_node(b, "visited");
            }
        }
        for b in 0..self.n {
            if let Some(state) = self.into[b].clone() {
                self.transfer(b, state, true);
            }
        }
        improved
    }

    /// Decide every array access: "safe" if the whole range of the index is inside the array, "alarm" if
    /// some of it is outside, "unreached" if no path gets to the access.
    fn check(&mut self) -> Vec<&'static str> {
        let graph = self.graph;
        let mut verdicts = Vec::new();
        for b in 0..self.n {
            let mut state = self.into[b].clone();
            for k in 0..self.blocks[b].len() {
                let row = self.entry_row[b] + 1 + k;
                let access = self.blocks[b][k].access;
                let Some(state) = state.as_mut() else {
                    if access {
                        verdicts.push("unreached");
                    }
                    continue;
                };
                let target = self.blocks[b][k].target.clone();
                let v = self.index_of(&target);
                if !access {
                    let range = self.evaluate(&self.blocks[b][k].tokens, state);
                    state[2 * v] = range.0;
                    state[2 * v + 1] = range.1;
                    continue;
                }
                let lo = state[2 * v];
                let hi = state[2 * v + 1];
                let safe = lo >= 0 && hi <= self.length - 1;
                verdicts.push(if safe { "safe" } else { "alarm" });
                self.table().mark(row, 2 * v, if safe { "done" } else { "target" });
                self.table().mark(row, 2 * v + 1, if safe { "done" } else { "target" });
                if !safe {
                    self.t.note(format!(
                        "a[{target}] in {}: {target} may be anywhere in {}, and the array has elements 0 to {}",
                        graph.label(b),
                        interval(lo, hi),
                        self.length - 1
                    ));
                }
            }
        }
        verdicts
    }

    /// Read the program, write the guards on the edges, and make the table of ranges: a row for the entry
    /// of every block and for every statement, and two columns for every variable.
    fn make_table(&mut self, input: &Json) -> TracedGrid {
        let graph = self.graph;
        for block in input["blocks"].as_array() {
            let mut statements = Vec::new();
            for item in block.as_array() {
                let access = !item.contains("def");
                let target = item[if access { "index" } else { "def" }].as_str().to_string();
                self.remember(&target);
                let mut tokens = Vec::new();
                if !access {
                    for token in item["expr"].as_array() {
                        tokens.push(token.as_str().to_string());
                        if token.as_str().as_bytes()[0].is_ascii_lowercase() {
                            self.remember(token.as_str());
                        }
                    }
                }
                statements.push(Statement { access, target, tokens });
            }
            self.blocks.push(statements);
        }
        for item in input["guards"].as_array() {
            let mut guard =
                Guard { present: item.len() > 0, variable: String::new(), comparison: String::new(), constant: 0 };
            if guard.present {
                guard.variable = item[0].as_str().to_string();
                guard.comparison = item[1].as_str().to_string();
                guard.constant = item[2].as_i64();
                self.remember(&guard.variable);
            }
            self.guards.push(guard);
        }
        self.widen_at = vec![false; self.n]; // the blocks an edge leads back to: every loop passes through one
        for edge in graph.edges() {
            let guard = &self.guards[self.edges.len()];
            self.edges.push((edge.u, edge.v));
            if edge.u >= edge.v {
                self.widen_at[edge.v] = true;
            }
            if guard.present {
                graph.label_edge(
                    edge.u,
                    edge.v,
                    &format!("{} {} {}", guard.variable, guard.comparison, guard.constant),
                );
            }
        }
        let mut labels = Vec::new();
        for b in 0..self.n {
            self.entry_row.push(labels.len());
            labels.push(format!("{} entry", graph.label(b)));
            for statement in &self.blocks[b] {
                if statement.access {
                    labels.push(format!("a[{}] = 0", statement.target));
                } else {
                    labels.push(format!("{} = {}", statement.target, statement.tokens.join(" ")));
                }
            }
        }
        let mut columns = Vec::new();
        for name in &self.variables {
            columns.push(format!("{name} min"));
            columns.push(format!("{name} max"));
        }
        self.shown = vec![vec![None; columns.len()]; labels.len()];
        self.t.table("ranges", &labels, &columns)
    }

    fn remember(&mut self, name: &str) {
        if !self.variables.iter().any(|v| v == name) {
            self.variables.push(name.to_string());
        }
    }

    fn index_of(&self, name: &str) -> usize {
        self.variables.iter().position(|v| v == name).unwrap_or(self.variables.len())
    }

    /// Write the range of variable v into a row of the table, if it is not there already.
    fn show(&mut self, row: usize, v: usize, state: &State) {
        for c in 2 * v..=2 * v + 1 {
            if self.shown[row][c] != Some(state[c]) {
                self.shown[row][c] = Some(state[c]);
                if -INF < state[c] && state[c] < INF {
                    self.table().set(row, c, state[c]);
                } else {
                    self.table().set_text(row, c, &bound(state[c]));
                }
            }
        }
    }

    fn show_entry(&mut self, b: usize) {
        let state = self.into[b].clone().unwrap();
        for v in 0..self.variables.len() {
            self.show(self.entry_row[b], v, &state);
        }
    }

    /// The range of a variable, or the single value of a constant.
    fn operand(&self, token: &str, state: &State) -> (i64, i64) {
        let v = self.index_of(token);
        if v < self.variables.len() {
            return (state[2 * v], state[2 * v + 1]);
        }
        let value: i64 = token.parse().unwrap();
        (value, value)
    }

    /// The range of `operand`, `operand + operand` or `operand - operand`.
    fn evaluate(&self, tokens: &[String], state: &State) -> (i64, i64) {
        let first = self.operand(&tokens[0], state);
        if tokens.len() == 1 {
            return first;
        }
        let mut other = self.operand(&tokens[2], state);
        if tokens[1] == "-" {
            other = (-other.1, -other.0);
        } else if tokens[1] != "+" {
            panic!("unknown operator {}", tokens[1]);
        }
        let lo = if first.0 == -INF || other.0 == -INF { -INF } else { clamp(first.0 + other.0) };
        let hi = if first.1 == INF || other.1 == INF { INF } else { clamp(first.1 + other.1) };
        (lo, hi)
    }

    /// The state at the end of block b, given the state at its start.
    fn transfer(&mut self, b: usize, mut state: State, visible: bool) -> State {
        for k in 0..self.blocks[b].len() {
            let v = self.index_of(&self.blocks[b][k].target);
            if !self.blocks[b][k].access {
                let range = self.evaluate(&self.blocks[b][k].tokens, &state);
                state[2 * v] = range.0;
                state[2 * v + 1] = range.1;
            }
            if visible {
                self.show(self.entry_row[b] + 1 + k, v, &state);
            }
        }
        state
    }

    /// The part of a state in which a guard holds, or nothing if it holds nowhere in it.
    fn refine(&self, state: &State, guard: &Guard) -> Option<State> {
        if !guard.present {
            return Some(state.clone());
        }
        let v = self.index_of(&guard.variable);
        let mut lo = state[2 * v];
        let mut hi = state[2 * v + 1];
        if guard.comparison == "<" {
            hi = hi.min(guard.constant - 1);
        } else if guard.comparison == "<=" {
            hi = hi.min(guard.constant);
        } else if guard.comparison == ">" {
            lo = lo.max(guard.constant + 1);
        } else if guard.comparison == ">=" {
            lo = lo.max(guard.constant);
        } else {
            panic!("unknown comparison {}", guard.comparison);
        }
        if lo > hi {
            return None;
        }
        let mut out = state.clone();
        out[2 * v] = lo;
        out[2 * v + 1] = hi;
        Some(out)
    }

    /// The first variable whose range differs between two states, in words.
    fn describe(&self, old: &State, now: &State) -> String {
        for v in 0..self.variables.len() {
            if old[2 * v] != now[2 * v] || old[2 * v + 1] != now[2 * v + 1] {
                return format!(
                    "{} grew from {} to {}",
                    self.variables[v],
                    interval(old[2 * v], old[2 * v + 1]),
                    interval(now[2 * v], now[2 * v + 1])
                );
            }
        }
        "nothing changed".to_string()
    }
}

fn count(verdicts: &[&str], wanted: &str) -> usize {
    verdicts.iter().filter(|&&v| v == wanted).count()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Index proved in bounds");
    t.legend("target", "Index may be out of bounds");
    t.set("array length", &input["length"]);
    let graph = t.graph("cfg", &input["cfg"]);
    let mut analysis = IntervalAnalysis::new(&graph, input, t);
    if !analysis.analyse() {
        t.note(format!(
            "Gave up after {} block visits with the ranges still growing: nothing is proved. Without widening the \
             analysis needs as many rounds as the loop itself",
            analysis.visits
        ));
        return;
    }
    if !analysis.widening {
        let verdicts = analysis.check();
        t.note(format!(
            "The ranges stopped changing after {} block visits, with no widening and so nothing to narrow. Accesses \
             proved in bounds: {} of {}",
            analysis.visits,
            count(&verdicts, "safe"),
            verdicts.len()
        ));
        return;
    }
    let first = analysis.check();
    if count(&first, "alarm") > 0 {
        t.note("Widening may have thrown away more than it had to: one narrowing pass, then the check again");
    } else {
        t.note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same");
    }
    analysis.narrowing_pass();
    let verdicts = analysis.check();
    t.note(format!(
        "After {} block visits and one narrowing pass: {} of {} accesses proved in bounds, {} reported",
        analysis.visits,
        count(&verdicts, "safe"),
        verdicts.len(),
        count(&verdicts, "alarm")
    ));
}
