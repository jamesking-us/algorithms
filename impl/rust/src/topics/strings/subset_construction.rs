//! Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.

use std::collections::HashMap;

use algoviz::prelude::*;

fn set_name(states: &[usize]) -> String {
    let names: Vec<String> = states.iter().map(|s| s.to_string()).collect();
    format!("{{{}}}", names.join(","))
}

/// A, B, C, ... for the DFA's states, in the order they are found.
fn state_name(k: usize) -> String {
    if k < 26 { ((b'A' + k as u8) as char).to_string() } else { format!("S{k}") }
}

/// An arrow of the NFA: where it leads, and its letters; no letters means ε.
struct Arrow {
    to: usize,
    letters: String,
}

/// The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
///
/// Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
/// on a letter leads to the set the NFA can reach by reading that letter from any of them.
struct SubsetConstruction {
    t: Tracer,
    start: usize,
    accepting: Vec<bool>,
    arrows: Vec<Vec<Arrow>>,
    alphabet: Vec<char>,
    nfa: TracedGraph,
    dfa: TracedNodes,
    sets: Vec<Vec<usize>>,         // the NFA states of each DFA state
    found: HashMap<String, usize>, // a set's name to its DFA state
    states: Vec<Node>,
    loops: Vec<String>, // the letters on which each DFA state stays where it is
}

impl SubsetConstruction {
    fn new(input: &Json, t: &Tracer) -> SubsetConstruction {
        let positions = input["nodes"].as_array();
        let n = positions.len();
        let start = input["start"].as_usize();
        let mut accepting = vec![false; n];
        for s in input["accept"].as_array() {
            accepting[s.as_usize()] = true;
        }
        // The arrows out of each state, in input order.
        let mut arrows: Vec<Vec<Arrow>> = (0..n).map(|_| Vec::new()).collect();
        let mut loops = vec![String::new(); n];
        let mut letters_seen = Vec::new();
        for edge in input["edges"].as_array() {
            let u = edge[0].as_usize();
            let v = edge[1].as_usize();
            let letters = edge[2].as_str().to_string();
            if u == v {
                loops[u] += if letters.is_empty() { "ε" } else { &letters };
            }
            letters_seen.extend(letters.chars());
            arrows[u].push(Arrow { to: v, letters });
        }
        letters_seen.sort();
        letters_seen.dedup();

        // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
        let mut nodes = Vec::new();
        for s in 0..n {
            let label = format!("{s}{}", if loops[s].is_empty() { String::new() } else { format!(" ↺{}", loops[s]) });
            nodes.push(Json::object(vec![
                ("label", Json::from(label)),
                ("x", Json::from(&positions[s][0])),
                ("y", Json::from(&positions[s][1])),
            ]));
        }
        let mut edges = Vec::new();
        for edge in input["edges"].as_array() {
            if edge[0].as_i64() != edge[1].as_i64() {
                edges.push(Json::from(vec![Json::from(&edge[0]), Json::from(&edge[1])]));
            }
        }
        let spec = Json::object(vec![
            ("directed", Json::from(true)),
            ("nodes", Json::from(nodes)),
            ("edges", Json::from(edges)),
        ]);
        let nfa = t.graph("nfa", &spec);
        for edge in input["edges"].as_array() {
            let u = edge[0].as_usize();
            let v = edge[1].as_usize();
            if u != v {
                let letters = edge[2].as_str();
                let shown = letters.chars().map(|c| c.to_string()).collect::<Vec<_>>().join(",");
                nfa.label_edge(u, v, if letters.is_empty() { "ε" } else { &shown });
            }
        }
        for s in 0..n {
            if accepting[s] {
                nfa.mark_node(s, "target");
            }
        }
        let dfa = t.nodes("dfa", "tree");
        SubsetConstruction {
            t: t.clone(),
            start,
            accepting,
            arrows,
            alphabet: letters_seen,
            nfa,
            dfa,
            sets: Vec::new(),
            found: HashMap::new(),
            states: Vec::new(),
            loops: Vec::new(),
        }
    }

    fn build(&mut self) {
        self.nfa.mark_node(self.start, "frontier");
        let first = self.closure(&[self.start]);
        self.state_for(&first);
        for &s in &self.sets[0] {
            self.nfa.mark_node(s, self.rest(s));
        }
        // The states not yet processed are those from k on, in the order found.
        let mut k = 0;
        while k < self.sets.len() {
            let current = self.sets[k].clone();
            self.dfa.mark(self.states[k], "active");
            for &s in &current {
                self.nfa.mark_node(s, "active");
            }
            for a in 0..self.alphabet.len() {
                let letter = self.alphabet[a];
                self.t.set("letter", letter.to_string());
                let moved = self.step(&current, letter);
                let reached = self.closure(&moved);
                if !reached.is_empty() {
                    // no arrow at all is left out, rather than leading to an empty set
                    let target = self.state_for(&reached);
                    if target == k {
                        self.loops[k].push(letter);
                        self.dfa.note(self.states[k], format!("↺{}", self.loops[k]));
                    } else {
                        let (from, to) = (self.states[k], self.states[target]);
                        self.dfa.set_child(from, &letter.to_string(), to);
                    }
                }
                for &s in &reached {
                    let in_current = current.contains(&s);
                    self.nfa.mark_node(s, if in_current { "active" } else { self.rest(s) });
                }
            }
            for &s in &current {
                self.nfa.mark_node(s, self.rest(s));
            }
            self.dfa.mark(self.states[k], "done");
            k += 1;
        }
        self.t.set("letter", Json::Null);
        for k in 0..self.sets.len() {
            if self.sets[k].iter().any(|&s| self.accepting[s]) {
                self.dfa.mark(self.states[k], "target");
            }
        }
    }

    /// How an NFA state is drawn when it is not in play: accepting states stay marked.
    fn rest(&self, s: usize) -> &'static str {
        if self.accepting[s] { "target" } else { "idle" }
    }

    /// The NFA states one arrow labelled `letter` away from any of `states`.
    fn step(&self, states: &[usize], letter: char) -> Vec<usize> {
        let mut reached = Vec::new();
        for &s in states {
            for arrow in &self.arrows[s] {
                if arrow.letters.contains(letter) {
                    self.nfa.inspect(s, arrow.to);
                    if !reached.contains(&arrow.to) {
                        reached.push(arrow.to);
                        self.nfa.mark_node(arrow.to, "frontier");
                    }
                }
            }
        }
        reached
    }

    /// `states` and every NFA state reachable from them along ε-arrows alone, in increasing order.
    fn closure(&self, states: &[usize]) -> Vec<usize> {
        let mut inside = vec![false; self.arrows.len()];
        for &s in states {
            inside[s] = true;
        }
        let mut stack = states.to_vec();
        while let Some(s) = stack.pop() {
            for arrow in &self.arrows[s] {
                if arrow.letters.is_empty() {
                    self.nfa.inspect(s, arrow.to);
                    if !inside[arrow.to] {
                        inside[arrow.to] = true;
                        self.nfa.mark_node(arrow.to, "frontier");
                        stack.push(arrow.to);
                    }
                }
            }
        }
        (0..inside.len()).filter(|&s| inside[s]).collect()
    }

    /// The DFA state for a set of NFA states, made if the set has not been seen before.
    fn state_for(&mut self, states: &[usize]) -> usize {
        let name = set_name(states);
        if let Some(&k) = self.found.get(&name) {
            return k;
        }
        let k = self.sets.len();
        self.sets.push(states.to_vec());
        self.found.insert(name.clone(), k);
        let node = self.dfa.create_labelled(k, &state_name(k));
        self.states.push(node);
        self.loops.push(String::new());
        self.t.set(state_name(k), name);
        self.dfa.mark(self.states[k], "frontier");
        k
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Accepting");
    t.legend("done", "Processed");
    SubsetConstruction::new(input, t).build();
}
