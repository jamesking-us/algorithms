//! DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.

use std::collections::HashMap;

use algoviz::prelude::*;

/// The letters of each arrow, in the order the arrows first appear.
type Arrows = Vec<((usize, usize), String)>;

fn add_letter(arrows: &mut Arrows, u: usize, v: usize, letter: char) {
    for (ends, letters) in arrows.iter_mut() {
        if ends.0 == u && ends.1 == v {
            letters.push(letter);
            return;
        }
    }
    arrows.push(((u, v), letter.to_string()));
}

/// A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
/// since the drawing cannot show them.
fn drawing(labels: &[String], places: &[(Json, Json)], arrows: &Arrows) -> Json {
    let mut nodes = Vec::new();
    for s in 0..labels.len() {
        let mut lp = String::new();
        for (ends, letters) in arrows {
            if ends.0 == s && ends.1 == s {
                lp = letters.clone();
            }
        }
        let label = if lp.is_empty() { labels[s].clone() } else { format!("{} ↺{lp}", labels[s]) };
        nodes.push(Json::object(vec![
            ("label", Json::from(label)),
            ("x", places[s].0.clone()),
            ("y", places[s].1.clone()),
        ]));
    }
    let mut edges = Vec::new();
    for (ends, _) in arrows {
        if ends.0 != ends.1 {
            edges.push(Json::from(vec![ends.0, ends.1]));
        }
    }
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::from(nodes)), ("edges", Json::from(edges))])
}

fn label_arrows(graph: &TracedGraph, arrows: &Arrows) {
    for (ends, letters) in arrows {
        if ends.0 != ends.1 {
            let shown = letters.chars().map(|c| c.to_string()).collect::<Vec<_>>().join(",");
            graph.label_edge(ends.0, ends.1, &shown);
        }
    }
}

/// A complete DFA: from every state, one transition on every letter. State 0 is the start.
struct Minimiser {
    t: Tracer,
    places: Vec<(Json, Json)>,
    accepting: Vec<bool>,
    alphabet: Vec<char>,
    delta: Vec<Vec<usize>>,
    graph: TracedGraph,
    table: TracedGrid,
    reachable: Vec<usize>,
}

impl Minimiser {
    fn new(input: &Json, t: &Tracer) -> Minimiser {
        let places: Vec<(Json, Json)> =
            input["nodes"].as_array().iter().map(|place| (place[0].clone(), place[1].clone())).collect();
        let n = places.len();
        let mut accepting = vec![false; n];
        for s in input["accept"].as_array() {
            accepting[s.as_usize()] = true;
        }
        let mut alphabet: Vec<char> = Vec::new();
        for edge in input["edges"].as_array() {
            alphabet.extend(edge[2].as_str().chars());
        }
        alphabet.sort();
        alphabet.dedup();
        let mut delta = vec![vec![0; alphabet.len()]; n]; // delta[s][c]: where letter c leads from s
        let mut arrows = Arrows::new();
        for edge in input["edges"].as_array() {
            let u = edge[0].as_usize();
            let v = edge[1].as_usize();
            for letter in edge[2].as_str().chars() {
                add_letter(&mut arrows, u, v, letter);
                let c = alphabet.iter().position(|&l| l == letter).unwrap();
                delta[u][c] = v;
            }
        }
        let labels: Vec<String> = (0..n).map(|s| s.to_string()).collect();
        let graph = t.graph("dfa", &drawing(&labels, &places, &arrows));
        label_arrows(&graph, &arrows);
        for s in 0..n {
            if accepting[s] {
                graph.mark_node(s, "target");
            }
        }
        let mut columns = vec!["block".to_string()];
        columns.extend(alphabet.iter().map(|letter| letter.to_string()));
        let table = t.table("blocks", &labels, &columns);
        Minimiser { t: t.clone(), places, accepting, alphabet, delta, graph, table, reachable: Vec::new() }
    }

    fn letters(&self) -> usize {
        self.alphabet.len()
    }

    /// Only states that some input can reach matter: walk the transitions from the start.
    fn find_reachable(&mut self) {
        let n = self.delta.len();
        let mut seen = vec![false; n];
        seen[0] = true;
        self.reachable = vec![0];
        let mut head = 0;
        while head < self.reachable.len() {
            let s = self.reachable[head];
            head += 1;
            for c in 0..self.letters() {
                let v = self.delta[s][c];
                self.graph.inspect(s, v);
                if !seen[v] {
                    seen[v] = true;
                    self.reachable.push(v);
                }
            }
        }
        self.reachable.sort();
        for s in 0..n {
            if !seen[s] {
                self.graph.mark_node(s, "rejected");
            }
        }
    }

    /// Moore's algorithm. Returns the number of blocks in the final partition.
    fn refine(&mut self) -> usize {
        // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
        let mut number: HashMap<Vec<i64>, usize> = HashMap::new();
        for k in 0..self.reachable.len() {
            let s = self.reachable[k];
            let signature = vec![if self.accepting[s] { 1 } else { 0 }];
            let size = number.len();
            let block = *number.entry(signature).or_insert(size);
            self.table.set(s, 0, block);
            self.graph.set_value(s, block);
        }
        let mut count = number.len();
        self.t.set("blocks", count);
        let mut rounds = 0;
        loop {
            rounds += 1;
            self.t.set("round", rounds);
            // Where does each letter lead, block by block?
            for k in 0..self.reachable.len() {
                let s = self.reachable[k];
                for c in 0..self.letters() {
                    let v = self.delta[s][c];
                    self.graph.inspect(s, v);
                    let block = self.table.get(v, 0);
                    self.table.set(s, 1 + c, block);
                }
            }
            // States stay together only if they agree on their own block and on every letter's.
            number.clear();
            for k in 0..self.reachable.len() {
                let s = self.reachable[k];
                let mut signature = Vec::new();
                for col in 0..1 + self.letters() {
                    signature.push(self.table.get(s, col));
                }
                let size = number.len();
                let block = *number.entry(signature).or_insert(size);
                self.table.set(s, 0, block);
                self.graph.set_value(s, block);
            }
            let now = number.len();
            if now == count {
                self.t.note(format!("Round {rounds} split no block: the {count} blocks are final"));
                return count;
            }
            self.t.note(format!("Round {rounds} split {count} blocks into {now}"));
            count = now;
            self.t.set("blocks", count);
        }
    }

    /// One state per block, placed where its first state is, with the transitions of that state.
    fn build_minimal(&self, count: usize) {
        let mut first: Vec<Option<usize>> = vec![None; count];
        let mut members = vec![String::new(); count];
        for &s in &self.reachable {
            let block = self.table.value(s, 0) as usize;
            if !members[block].is_empty() {
                members[block].push(',');
            }
            members[block] += &s.to_string();
            if first[block].is_none() {
                first[block] = Some(s);
            }
        }
        let first: Vec<usize> = first.into_iter().map(|s| s.unwrap()).collect();
        let mut arrows = Arrows::new();
        for block in 0..count {
            for c in 0..self.letters() {
                let target = self.table.value(self.delta[first[block]][c], 0) as usize;
                add_letter(&mut arrows, block, target, self.alphabet[c]);
            }
        }
        let places: Vec<(Json, Json)> = first.iter().map(|&s| self.places[s].clone()).collect();
        let minimal = self.t.graph("minimal", &drawing(&members, &places, &arrows));
        label_arrows(&minimal, &arrows);
        for block in 0..count {
            if self.accepting[first[block]] {
                minimal.mark_node(block, "target");
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Accepting");
    t.legend("rejected", "Unreachable");
    let mut minimiser = Minimiser::new(input, t);
    minimiser.find_reachable();
    let count = minimiser.refine();
    minimiser.build_minimal(count);
}
