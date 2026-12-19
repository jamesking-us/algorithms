//! A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
//! cutting one in two, inserting and deleting move a few links instead of copying the text.

use algoviz::prelude::*;

/// A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
///
/// Every other node has two children, and its value is its weight: the number of characters
/// under its left child. The tree is not rebalanced.
struct Rope {
    t: Tracer,
    nodes: TracedNodes,
    text: Vec<String>, // text[id] is the piece held by leaf number id
    root: Option<Node>,
}

impl Rope {
    fn new(t: &Tracer, pieces: &[String]) -> Rope {
        let mut rope = Rope { t: t.clone(), nodes: t.nodes("rope", "tree"), text: Vec::new(), root: None };
        rope.root = rope.build(pieces, 0, pieces.len());
        rope.nodes.pointer("root", rope.root);
        rope
    }

    /// The character at position i, counting from 0. The position must exist.
    fn index(&mut self, mut i: i64) -> char {
        let mut node = self.root.unwrap();
        self.t.set("i", i);
        self.nodes.pointer("cur", node);
        while self.nodes.left(node).is_some() {
            let weight = self.nodes.value(node);
            if i < weight {
                node = self.nodes.left(node).unwrap();
            } else {
                i -= weight; // skip the whole left subtree
                self.t.set("i", i);
                node = self.nodes.right(node).unwrap();
            }
            self.nodes.pointer("cur", node);
        }
        let letter = self.text[node.id()].as_bytes()[i as usize] as char;
        self.nodes.drop("cur");
        letter
    }

    /// Join a second rope, built from `pieces`, to the end of this one.
    fn concat(&mut self, pieces: &[String]) {
        let other = self.build(pieces, 0, pieces.len());
        if let Some(other) = other {
            self.nodes.pointer("tail", other);
            self.join(Some(other));
            self.nodes.drop("tail");
        }
    }

    /// Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own.
    fn split(&mut self, i: i64) -> Option<Node> {
        let tail = self.cut(i);
        if let Some(tail) = tail {
            self.nodes.pointer("tail", tail);
        }
        tail
    }

    /// Throw away a tree that `split` returned.
    fn discard(&mut self, tail: Option<Node>) {
        if tail.is_some() {
            self.nodes.drop("tail");
            self.release(tail);
        }
    }

    /// Put a piece of text, not empty, in before position i: one split and two concatenations.
    fn insert(&mut self, i: i64, piece: &str) {
        let tail = self.split(i);
        let leaf = self.make_leaf(piece);
        self.join(Some(leaf));
        if tail.is_some() {
            self.join(tail);
            self.nodes.drop("tail");
        }
    }

    /// Remove the characters from position i up to but not including j: two splits and one concatenation.
    fn remove(&mut self, i: i64, j: i64) {
        let tail = self.split(j);
        let middle = self.cut(i);
        self.release(middle);
        if tail.is_some() {
            self.join(tail);
            self.nodes.drop("tail");
        }
    }

    /// The text under a node, read off its leaves from left to right. Untraced.
    fn string_under(&self, node: Option<Node>) -> String {
        let Some(node) = node else {
            return String::new();
        };
        if self.nodes.left(node).is_none() {
            return self.text[node.id()].clone();
        }
        self.string_under(self.nodes.left(node)) + &self.string_under(self.nodes.right(node))
    }

    /// The whole text. Untraced.
    fn to_text(&self) -> String {
        self.string_under(self.root)
    }

    /// A new leaf holding a piece of text.
    fn make_leaf(&mut self, piece: &str) -> Node {
        let node = self.nodes.create_labelled(piece.len(), piece);
        if self.text.len() <= node.id() {
            self.text.resize(node.id() + 1, String::new());
        }
        self.text[node.id()] = piece.to_string();
        node
    }

    /// A balanced tree over pieces[lo, hi), or `None` if there are none.
    fn build(&mut self, pieces: &[String], lo: usize, hi: usize) -> Option<Node> {
        if lo == hi {
            return None;
        }
        if hi - lo == 1 {
            return Some(self.make_leaf(&pieces[lo]));
        }
        let mid = (lo + hi) / 2;
        let left = self.build(pieces, lo, mid);
        let right = self.build(pieces, mid, hi);
        let weight = self.length(left);
        let node = self.nodes.create(weight);
        self.nodes.set_left(node, left);
        self.nodes.set_right(node, right);
        Some(node)
    }

    /// How many characters are under a node: its own value plus those of the nodes down its right side.
    fn length(&self, mut node: Option<Node>) -> i64 {
        let mut total = 0;
        while let Some(n) = node {
            total += self.nodes.value(n); // a weight counts the left subtree, so only the right one is still to add
            node = self.nodes.right(n);
        }
        total
    }

    /// Concatenate: one new root above this rope and the tree `other`. No text is copied.
    fn join(&mut self, other: Option<Node>) {
        let Some(other) = other else {
            return;
        };
        let Some(root) = self.root else {
            self.root = Some(other);
            self.nodes.pointer("root", self.root);
            return;
        };
        let weight = self.length(Some(root));
        let node = self.nodes.create(weight);
        self.nodes.pointer("root", node);
        self.nodes.set_left(node, root);
        self.nodes.set_right(node, other);
        self.root = Some(node);
    }

    /// Split, without showing where the second tree is.
    fn cut(&mut self, i: i64) -> Option<Node> {
        let (first, second) = self.split_under(self.root, i);
        if first != self.root {
            self.root = first;
            self.nodes.pointer("root", self.root);
        }
        second
    }

    /// Cut the tree under `node` after its first i characters: (the part before, the part after).
    fn split_under(&mut self, node: Option<Node>, i: i64) -> (Option<Node>, Option<Node>) {
        let Some(n) = node else {
            return (None, node);
        };
        if i == 0 {
            return (None, node);
        }
        if self.nodes.left(n).is_none() {
            let piece = self.text[n.id()].clone();
            if i == piece.len() as i64 {
                return (node, None);
            }
            // The cut falls inside this piece: two shorter leaves replace it.
            let first = self.make_leaf(&piece[..i as usize]);
            let second = self.make_leaf(&piece[i as usize..]);
            self.nodes.free(n);
            return (Some(first), Some(second));
        }
        let weight = self.nodes.value(n);
        if i < weight {
            // The cut is in the left subtree: this node keeps what is after the cut.
            let (first, second) = self.split_under(self.nodes.left(n), i);
            if self.nodes.left(n) != second {
                self.nodes.set_left(n, second);
            }
            self.nodes.set_value(n, weight - i);
            return (first, node);
        }
        if i == weight {
            // The cut falls exactly between the two subtrees: this node is not needed any more.
            let first = self.nodes.left(n);
            let second = self.nodes.right(n);
            self.nodes.free(n);
            return (first, second);
        }
        // The cut is in the right subtree: this node keeps what is before the cut.
        let (first, second) = self.split_under(self.nodes.right(n), i - weight);
        if second.is_some() && self.nodes.right(n) != first {
            self.nodes.set_right(n, first);
        }
        (node, second)
    }

    /// Free every node of a tree that has been cut off.
    fn release(&mut self, node: Option<Node>) {
        let Some(n) = node else {
            return;
        };
        self.release(self.nodes.left(n));
        self.release(self.nodes.right(n));
        self.nodes.free(n);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut rope = Rope::new(t, &input["pieces"].as_string_vec());
    t.set("text", rope.to_text());
    let mut cut_off: Option<Node> = None; // what the last split cut off: shown until the next operation
    for operation in input["operations"].as_array() {
        let name = operation[0].as_str();
        rope.discard(cut_off);
        cut_off = None;
        if name == "index" {
            let i = operation[1].as_i64();
            let letter = rope.index(i);
            t.note(format!("Character {i} is \"{letter}\""));
        } else if name == "concat" {
            rope.concat(&operation[1].as_string_vec());
            t.set("text", rope.to_text());
        } else if name == "split" {
            let i = operation[1].as_i64();
            cut_off = rope.split(i);
            t.set("text", rope.to_text());
            t.note(format!(
                "Split after {i} characters: \"{}\" and \"{}\"",
                rope.to_text(),
                rope.string_under(cut_off)
            ));
        } else if name == "insert" {
            let i = operation[1].as_i64();
            let piece = operation[2].as_str();
            t.note(format!(
                "Insert \"{piece}\" before character {i}: split there, then join on the piece and the rest"
            ));
            rope.insert(i, piece);
            t.set("text", rope.to_text());
        } else if name == "delete" {
            let i = operation[1].as_i64();
            let j = operation[2].as_i64();
            t.note(format!("Delete characters {i} up to {j}: split at both ends, then join the outer parts"));
            rope.remove(i, j);
            t.set("text", rope.to_text());
        }
    }
}
