//! Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).

use std::collections::HashMap;

use algoviz::prelude::*;

const ROOT: usize = 0;

/// A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
/// as two positions: `start`, and `stop` for an internal node or the global end for a leaf.
///
/// The active point (node, edge, length) is where the next suffix to be added ends: `length`
/// characters down the link out of `node` that begins with the character at position `edge`.
/// `remainder` counts the suffixes still waiting to be added.
struct SuffixTree<'a> {
    text: &'a TracedText,
    s: Vec<u8>,
    t: &'a Tracer,
    tree: TracedNodes,
    start: Vec<i64>,
    stop: Vec<i64>, // the last position of an internal node's link; unused for a leaf
    is_leaf: Vec<bool>,
    link: Vec<usize>, // the suffix link of an internal node
    parent: Vec<Option<usize>>,
    children: Vec<HashMap<u8, usize>>, // by first character of the link
    drawn: Vec<String>,                // the label the link from the parent is drawn with
    visual: Vec<Node>,
    names: Vec<String>,
    leaves: Vec<usize>, // in the order made
    end: i64,           // the global end: every leaf's link runs to here
    internal: u8,       // internal nodes made so far, named A, B, C...
    active_node: usize,
    active_edge: i64,
    active_length: i64,
    remainder: i64,
}

impl<'a> SuffixTree<'a> {
    fn new(text: &'a TracedText, t: &'a Tracer) -> SuffixTree<'a> {
        let mut tree = SuffixTree {
            text,
            s: text.as_str().as_bytes().to_vec(),
            t,
            tree: t.nodes("suffix tree", "tree"),
            start: Vec::new(),
            stop: Vec::new(),
            is_leaf: Vec::new(),
            link: Vec::new(),
            parent: Vec::new(),
            children: Vec::new(),
            drawn: Vec::new(),
            visual: Vec::new(),
            names: Vec::new(),
            leaves: Vec::new(),
            end: -1,
            internal: 0,
            active_node: ROOT,
            active_edge: 0,
            active_length: 0,
            remainder: 0,
        };
        tree.new_node(-1, -1, false, "R");
        tree
    }

    fn visual(&self, v: usize) -> Node {
        self.visual[v]
    }

    fn show_active(&self) {
        let edge = if self.active_length > 0 {
            (self.s[self.active_edge as usize] as char).to_string()
        } else {
            "-".to_string()
        };
        self.tree.pointer("active", self.visual(self.active_node));
        self.t.set("active point", format!("({}, {edge}, {})", self.names[self.active_node], self.active_length));
    }

    /// Phase i: add every suffix that ends with the character at position i.
    fn extend(&mut self, i: i64) {
        self.end = i; // rule 1: every leaf grows by one character, and no leaf is visited
        self.redraw_leaves();
        self.remainder += 1;
        self.show_remainder(i);
        let mut last_new: Option<usize> = None; // the internal node made last in this phase, waiting for its suffix link
        while self.remainder > 0 {
            if self.active_length == 0 {
                self.active_edge = i;
            }
            let c = self.text.get(self.active_edge) as u8;
            let found = self.children[self.active_node].get(&c).copied();
            match found {
                None => {
                    // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
                    self.new_leaf(self.active_node, i);
                    if let Some(v) = last_new {
                        self.set_link(v, self.active_node);
                        last_new = None;
                    }
                }
                Some(next) => {
                    let length = self.edge_length(next);
                    if self.active_length >= length {
                        // The active point lies beyond this link: walk down to the node at its end and try again.
                        self.active_edge += length;
                        self.active_length -= length;
                        self.active_node = next;
                        self.show_active();
                        continue;
                    }
                    if self.text.equal(self.start[next] + self.active_length, self.text, i) {
                        // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
                        if let Some(v) = last_new {
                            self.set_link(v, self.active_node);
                        }
                        self.active_length += 1;
                        self.show_active();
                        self.t.note(format!(
                            "'{}' already follows the active point: rule 3, the phase ends with {} suffix{} still to add",
                            self.s[i as usize] as char,
                            self.remainder,
                            if self.remainder > 1 { "es" } else { "" }
                        ));
                        break;
                    }
                    // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
                    let middle = self.split(next);
                    self.new_leaf(middle, i);
                    if let Some(v) = last_new {
                        self.set_link(v, middle);
                    }
                    last_new = Some(middle);
                }
            }
            self.remainder -= 1;
            self.show_remainder(i);
            if self.active_node == ROOT && self.active_length > 0 {
                self.active_length -= 1; // the next suffix is one character shorter: drop its first character
                self.active_edge = i - self.remainder + 1;
            } else if self.active_node != ROOT {
                self.active_node = self.link[self.active_node]; // the same place for the next shorter suffix
            }
            self.show_active();
        }
    }

    fn new_node(&mut self, start: i64, stop: i64, leaf: bool, name: &str) -> usize {
        let v = self.start.len();
        self.start.push(start);
        self.stop.push(stop);
        self.is_leaf.push(leaf);
        self.link.push(ROOT);
        self.parent.push(None);
        self.children.push(HashMap::new());
        self.drawn.push(String::new());
        self.names.push(name.to_string());
        let node = self.tree.create_labelled(v, name);
        self.visual.push(node);
        v
    }

    fn last(&self, v: usize) -> i64 {
        if self.is_leaf[v] { self.end } else { self.stop[v] }
    }

    fn edge_length(&self, v: usize) -> i64 {
        self.last(v) - self.start[v] + 1
    }

    /// Make v the child of `above` on the link that begins with v's first character, and draw that link.
    fn hang(&mut self, above: usize, v: usize) {
        let from = self.start[v] as usize;
        let label = String::from_utf8(self.s[from..from + self.edge_length(v) as usize].to_vec()).unwrap();
        self.children[above].insert(label.as_bytes()[0], v);
        let (up, down) = (self.visual(above), self.visual(v));
        self.tree.set_child(up, &label, down);
        if self.parent[v] == Some(above) && !self.drawn[v].is_empty() && self.drawn[v] != label {
            let old = self.drawn[v].clone();
            self.tree.set_child(up, &old, None); // the old drawing of the same link
        }
        self.parent[v] = Some(above);
        self.drawn[v] = label;
    }

    fn set_link(&mut self, v: usize, target: usize) {
        self.link[v] = target;
        self.tree.note(self.visual(v), format!("→{}", self.names[target]));
    }

    fn show_remainder(&self, i: i64) {
        self.t.set("remainder", self.remainder);
        self.text.range("remainder", i - self.remainder + 1, i);
    }

    fn new_leaf(&mut self, above: usize, i: i64) -> usize {
        let leaf = self.new_node(i, -1, true, &(i - self.remainder + 1).to_string()); // named by the suffix it ends
        self.leaves.push(leaf);
        self.hang(above, leaf);
        leaf
    }

    /// Put a new internal node on the link to `next`, `active_length` characters down.
    fn split(&mut self, next: usize) -> usize {
        let above = self.active_node;
        let old = self.drawn[next].clone();
        self.t.note(format!("Split the link \"{old}\" after \"{}\"", &old[..self.active_length as usize]));
        let start = self.start[next];
        let name = ((b'A' + self.internal) as char).to_string();
        let middle = self.new_node(start, start + self.active_length - 1, false, &name);
        self.internal += 1;
        self.hang(above, middle);
        self.start[next] += self.active_length;
        self.hang(middle, next);
        self.tree.set_child(self.visual(above), &old, None);
        middle
    }

    /// Only the drawing: each leaf's link ends at the global end, so in memory nothing changes.
    fn redraw_leaves(&mut self) {
        for k in 0..self.leaves.len() {
            let leaf = self.leaves[k];
            self.hang(self.parent[leaf].unwrap(), leaf);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Leaf");
    let text = t.text("text", input["text"].as_str());
    let mut tree = SuffixTree::new(&text, t);
    tree.tree.pointer("root", tree.visual(ROOT));
    tree.show_active();
    for i in 0..text.size() as i64 {
        text.pointer("i", i);
        t.set("end", i);
        tree.extend(i);
    }
    text.pointer("i", -1);
    if tree.remainder > 0 {
        // only when the text does not end with a unique character
        text.range("remainder", 0, -1);
    }
    for &leaf in &tree.leaves {
        tree.tree.mark(tree.visual(leaf), "done");
    }
    t.note(format!(
        "{} leaves, one for each suffix, and the $ keeps every suffix from ending inside another",
        tree.leaves.len()
    ));
}
