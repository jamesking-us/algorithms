//! Aho-Corasick: find every occurrence of several patterns in one pass over a text.

use algoviz::prelude::*;

const ALPHABET: &str = "abcdefghijklmnopqrstuvwxyz";

/// A trie of the patterns with a failure link at every node.
///
/// The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
/// string spelled on the way down to it, and its failure link leads to the node for the
/// longest proper suffix of that string that is also in the trie.
struct Automaton {
    t: Tracer,
    patterns: Vec<String>,
    nodes: TracedNodes,
    root: Node,
    // Four facts about every node, by node id.
    spelled: Vec<String>,      // the letters from the root to the node
    ends: Vec<Option<usize>>,  // the pattern that ends at the node, or None
    fail: Vec<Option<Node>>,   // where to carry on when no child fits
    output: Vec<Option<Node>>, // the nearest node along the failure links where a pattern ends
}

impl Automaton {
    fn new(patterns: Vec<String>, t: &Tracer) -> Automaton {
        let mut nodes = t.nodes("trie", "tree");
        let root = nodes.create_labelled(0, "·");
        let mut automaton = Automaton {
            t: t.clone(),
            patterns,
            nodes,
            root,
            spelled: vec![String::new()],
            ends: vec![None],
            fail: vec![None],
            output: vec![None],
        };
        for index in 0..automaton.patterns.len() {
            let pattern = automaton.patterns[index].clone();
            automaton.insert(index, &pattern);
        }
        automaton.link();
        automaton
    }

    /// Every occurrence in the text, as (start position, index of the pattern), in the order found.
    fn find_all(&self, text: &TracedText) -> Vec<(i64, usize)> {
        let mut found = Vec::new();
        let mut shown = String::new();
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        for i in 0..text.size() as i64 {
            text.pointer("i", i);
            let letter = text.get(i).to_string();
            cur = self.step(cur, &letter, "cur");
            // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
            let mut hit = if self.ends[cur.id()].is_some() { Some(cur) } else { self.output[cur.id()] };
            while let Some(h) = hit {
                let index = self.ends[h.id()].unwrap();
                let pattern = &self.patterns[index];
                let start = i - pattern.len() as i64 + 1;
                found.push((start, index));
                if !shown.is_empty() {
                    shown += ", ";
                }
                shown += &format!("{pattern} at {start}");
                self.nodes.pointer("hit", h);
                text.range("match", start, i);
                self.t.set("matches", &shown);
                hit = self.output[h.id()];
            }
            if self.ends[cur.id()].is_some() || self.output[cur.id()].is_some() {
                self.nodes.drop("hit");
            }
        }
        found
    }

    fn create(&mut self, label: &str, spelled: String) -> Node {
        let node = self.nodes.create_labelled(0, label);
        self.spelled.push(spelled);
        self.ends.push(None);
        self.fail.push(None);
        self.output.push(None);
        node
    }

    /// Add one pattern to the trie, as in any trie.
    fn insert(&mut self, index: usize, pattern: &str) {
        self.t.note(format!("Insert \"{pattern}\""));
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        for ch in pattern.chars() {
            let letter = ch.to_string();
            let child = match self.nodes.child(cur, &letter) {
                Some(child) => child,
                None => {
                    let spelled = format!("{}{letter}", self.spelled[cur.id()]);
                    let child = self.create(&letter, spelled);
                    self.nodes.set_child(cur, &letter, child);
                    child
                }
            };
            cur = child;
            self.nodes.pointer("cur", cur);
        }
        self.ends[cur.id()] = Some(index);
        self.nodes.mark(cur, "done");
    }

    /// Give every node its failure link, level by level, so that shorter strings come first.
    fn link(&mut self) {
        self.t.note("Failure links, level by level. A node with no note falls back to the root");
        let mut queue = vec![self.root];
        let mut head = 0;
        while head < queue.len() {
            let node = queue[head];
            head += 1;
            for ch in ALPHABET.chars() {
                let letter = ch.to_string();
                let Some(child) = self.nodes.child(node, &letter) else {
                    continue;
                };
                self.nodes.pointer("cur", child);
                let target;
                if node == self.root {
                    target = self.root; // one letter has no proper suffix but the empty string
                    self.nodes.pointer("fall", target);
                } else {
                    // The child's string is the parent's plus a letter, so its suffixes are the
                    // parent's suffixes plus that letter: start from the parent's failure link.
                    let fall = self.fail[node.id()].unwrap();
                    self.nodes.pointer("fall", fall);
                    target = self.step(fall, &letter, "fall");
                }
                self.fail[child.id()] = Some(target);
                if target != self.root {
                    self.nodes.note(child, format!("→{}", self.spelled[target.id()]));
                }
                self.output[child.id()] =
                    if self.ends[target.id()].is_some() { Some(target) } else { self.output[target.id()] };
                queue.push(child);
            }
        }
        self.nodes.drop("fall");
        self.nodes.drop("cur");
    }

    /// The node for the longest suffix of node's string plus `letter` that is in the trie.
    ///
    /// Follows the child for the letter if there is one; otherwise falls back along failure
    /// links until there is one, or until the root. The pointer named `tag` shows the walk.
    fn step(&self, mut node: Node, letter: &str, tag: &str) -> Node {
        while node != self.root && self.nodes.child(node, letter).is_none() {
            node = self.fail[node.id()].unwrap();
            self.nodes.pointer(tag, node);
        }
        if let Some(child) = self.nodes.child(node, letter) {
            node = child;
            self.nodes.pointer(tag, node);
        }
        node
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let patterns = input["patterns"].as_string_vec();
    let automaton = Automaton::new(patterns, t);
    let found = automaton.find_all(&text);
    if found.is_empty() {
        t.note("None of the patterns occurs in the text");
    }
}
