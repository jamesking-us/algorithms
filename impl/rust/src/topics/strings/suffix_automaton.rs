//! Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.

use algoviz::prelude::*;

const LEN: usize = 0; // the columns of the table of states
const LINK: usize = 1;

/// States joined by transitions, each labelled with a character.
///
/// A state stands for a set of substrings that end at the same places in the text. `len` is
/// the length of the longest of them, and the suffix `link` leads to the state of the longest
/// suffix that ends at more places. Reading a substring from state 0 along the transitions
/// always ends in a state; reading anything else falls off.
struct SuffixAutomaton {
    t: Tracer,
    table: TracedGrid,
    graph: TracedNodes,
    alphabet: Vec<char>,
    nodes: Vec<Node>, // node s is state s
    last: i64,
}

/// One row for each of the most states a text of n characters can need.
fn row_labels(n: i64) -> Vec<String> {
    (0..(n + 1).max(2 * n - 1)).map(|s| s.to_string()).collect()
}

impl SuffixAutomaton {
    fn new(text: &TracedText, t: &Tracer) -> SuffixAutomaton {
        let table = t.table("states", &row_labels(text.size() as i64), &["len", "link"]);
        let graph = t.nodes("automaton", "tree");
        let mut alphabet: Vec<char> = text.as_str().chars().collect();
        alphabet.sort();
        alphabet.dedup();
        let mut automaton = SuffixAutomaton { t: t.clone(), table, graph, alphabet, nodes: Vec::new(), last: 0 };
        automaton.last = automaton.new_state(0); // state 0 stands for the empty string
        automaton.table.set(0, LINK, -1);
        automaton
    }

    fn node(&self, s: i64) -> Node {
        self.nodes[s as usize]
    }

    /// Add one character to the end of the text read so far.
    fn extend(&mut self, ch: char) {
        let letter = ch.to_string();
        let last_len = self.table.get(self.last, LEN);
        let cur = self.new_state(last_len + 1);
        self.graph.pointer("cur", self.node(cur));
        // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
        let mut p = self.last;
        self.graph.pointer("p", self.node(p));
        while p >= 0 && self.graph.child(self.node(p), &letter).is_none() {
            let (from, to) = (self.node(p), self.node(cur));
            self.graph.set_child(from, &letter, to);
            p = self.follow(p, "p");
        }
        if p < 0 {
            self.table.set(cur, LINK, 0); // no shorter suffix occurred before: link to the empty string
        } else {
            let q = self.graph.child(self.node(p), &letter).unwrap().id() as i64;
            self.graph.pointer("q", self.node(q));
            let p_len = self.table.get(p, LEN);
            let q_len = self.table.get(q, LEN);
            if p_len + 1 == q_len {
                self.table.set(cur, LINK, q); // q's longest string is exactly the suffix: link to it
            } else {
                // q also holds longer strings that do not end here: split off a clone for the shorter ones.
                let clone = self.new_state(p_len + 1);
                self.graph.pointer("clone", self.node(clone));
                let q_link = self.table.get(q, LINK);
                self.table.set(clone, LINK, q_link);
                for k in 0..self.alphabet.len() {
                    let c = self.alphabet[k].to_string();
                    if let Some(target) = self.graph.child(self.node(q), &c) {
                        let from = self.node(clone);
                        self.graph.set_child(from, &c, target);
                    }
                }
                while p >= 0 && self.graph.child(self.node(p), &letter) == Some(self.node(q)) {
                    let (from, to) = (self.node(p), self.node(clone));
                    self.graph.set_child(from, &letter, to);
                    p = self.follow(p, "p");
                }
                self.table.set(q, LINK, clone);
                self.table.set(cur, LINK, clone);
                self.graph.drop("clone");
            }
            self.graph.drop("q");
        }
        self.graph.drop("p");
        self.last = cur;
        self.graph.pointer("last", self.node(cur));
    }

    /// The states of the text's suffixes: last, and everything along its suffix links.
    fn mark_suffixes(&self) {
        let mut p = self.last;
        while p > 0 {
            self.graph.mark(self.node(p), "done");
            p = self.table.get(p, LINK);
        }
    }

    /// Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one.
    fn count_distinct(&self) -> i64 {
        let mut total = 0;
        for s in 1..self.nodes.len() {
            let longest = self.table.get(s, LEN);
            let link = self.table.get(s, LINK);
            let shortest = self.table.get(link, LEN) + 1;
            total += longest - shortest + 1;
            self.t.set("distinct substrings", total);
        }
        total
    }

    fn new_state(&mut self, length: i64) -> i64 {
        let node = self.graph.create(self.nodes.len());
        self.nodes.push(node);
        self.table.set(node.id(), LEN, length);
        node.id() as i64
    }

    /// The suffix link of state p, shown by moving the pointer `name` there (-1 from state 0).
    fn follow(&self, mut p: i64, name: &str) -> i64 {
        p = self.table.get(p, LINK);
        if p >= 0 {
            self.graph.pointer(name, self.node(p));
        }
        p
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let mut automaton = SuffixAutomaton::new(&text, t);
    for i in 0..text.size() {
        text.pointer("i", i);
        automaton.extend(text.get(i));
        text.range("read", 0, i);
    }
    text.pointer("i", -1);
    automaton.graph.drop("cur");
    t.note(
        "Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in",
    );
    automaton.mark_suffixes();
    automaton.count_distinct();
}
