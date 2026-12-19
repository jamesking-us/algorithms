//! A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.

use algoviz::prelude::*;

const LESS: &str = "<"; // to letters that come before this one, in the same position of a word
const MATCH: &str = "="; // to the next letter of the words that have this letter here
const MORE: &str = ">"; // to letters that come after this one, in the same position

/// Stores words: non-empty strings of lowercase letters.
///
/// Each node holds one letter (its value is the letter's character code). Along the
/// `<` and `>` links the letters of one position form a binary search tree; following
/// `=` moves on to the next position. A word is stored if its walk ends at a marked node.
struct TernarySearchTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    ends_word: Vec<bool>, // does a word end at this node? By node id.
    marked: Vec<Node>,    // word ends the last prefix search marked as found
}

impl TernarySearchTree {
    fn new(t: &Tracer) -> TernarySearchTree {
        TernarySearchTree {
            t: t.clone(),
            nodes: t.nodes("tree", "tree"),
            root: None,
            ends_word: Vec::new(),
            marked: Vec::new(),
        }
    }

    /// Add a word, creating the nodes its walk is missing. Returns false if it was already there.
    fn insert(&mut self, word: &str) -> bool {
        self.clear_marks();
        self.t.note(format!("Insert \"{word}\""));
        let letters = word.as_bytes();
        let root = match self.root {
            Some(root) => root,
            None => {
                let root = self.create(letters[0]);
                self.root = Some(root);
                self.nodes.pointer("root", root);
                root
            }
        };
        let mut cur = root;
        let mut i = 0;
        self.t.set("letter", (letters[i] as char).to_string());
        loop {
            self.nodes.pointer("cur", cur);
            let here = self.nodes.value(cur);
            let letter = letters[i] as i64;
            let side;
            if letter < here {
                side = LESS;
            } else if letter > here {
                side = MORE;
            } else if i == letters.len() - 1 {
                break; // the last letter matches: the word ends at this node
            } else {
                side = MATCH;
                i += 1;
                self.t.set("letter", (letters[i] as char).to_string());
            }
            let child = match self.nodes.child(cur, side) {
                Some(child) => child,
                None => {
                    let child = self.create(letters[i]);
                    self.nodes.set_child(cur, side, child);
                    child
                }
            };
            cur = child;
        }
        let added = !self.ends_word[cur.id()];
        if added {
            self.ends_word[cur.id()] = true;
            self.nodes.mark(cur, "done");
        } else {
            self.t.note(format!("\"{word}\" is already stored: nothing changes"));
        }
        self.nodes.drop("cur");
        added
    }

    /// Is exactly this word stored?
    fn contains(&mut self, word: &str) -> bool {
        self.clear_marks();
        self.t.note(format!("Search for \"{word}\""));
        let end = self.walk(word);
        let found = end.is_some_and(|end| self.ends_word[end.id()]);
        if found {
            self.t.note(format!("A word ends here: \"{word}\" is stored"));
        } else if end.is_some() {
            self.t.note(format!("No word ends here: \"{word}\" is only the start of longer words"));
        }
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        found
    }

    /// Every stored word that starts with `prefix`, in alphabetical order.
    fn with_prefix(&mut self, prefix: &str) -> Vec<String> {
        self.clear_marks();
        self.t.note(format!("Find the words that start with \"{prefix}\""));
        let mut found = Vec::new();
        if let Some(end) = self.walk(prefix) {
            self.t.note(format!("Every word that starts with \"{prefix}\" ends at this node or below its \"=\" link"));
            if self.ends_word[end.id()] {
                self.add_found(end, prefix, &mut found);
            }
            self.collect(self.nodes.child(end, MATCH), prefix, &mut found);
        }
        self.t.set("found", if found.is_empty() { "none".to_string() } else { found.join(", ") });
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        found
    }

    /// Follow the letters of `text` down from the root. Returns the node of its last letter, or None.
    fn walk(&mut self, text: &str) -> Option<Node> {
        let letters = text.as_bytes();
        let mut cur = self.root;
        let mut i = 0;
        self.t.set("letter", (letters[i] as char).to_string());
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            let letter = letters[i] as i64;
            let side;
            if letter < here {
                side = LESS;
            } else if letter > here {
                side = MORE;
            } else if i == letters.len() - 1 {
                return Some(node);
            } else {
                side = MATCH;
                i += 1;
                self.t.set("letter", (letters[i] as char).to_string());
            }
            let child = self.nodes.child(node, side);
            if child.is_none() {
                self.t.note(format!("No \"{side}\" link here: nothing stored starts with \"{}\"", &text[..i + 1]));
            }
            cur = child;
        }
        None
    }

    /// Add every word in this subtree to `found`, in alphabetical order: `<` side, this node, `=` side, `>` side.
    fn collect(&mut self, node: Option<Node>, prefix: &str, found: &mut Vec<String>) {
        let Some(node) = node else {
            return;
        };
        self.collect(self.nodes.child(node, LESS), prefix, found);
        self.nodes.pointer("cur", node);
        let word = format!("{prefix}{}", self.nodes.peek(node) as u8 as char);
        if self.ends_word[node.id()] {
            self.add_found(node, &word, found);
        }
        self.collect(self.nodes.child(node, MATCH), &word, found);
        self.collect(self.nodes.child(node, MORE), prefix, found);
    }

    fn add_found(&mut self, node: Node, word: &str, found: &mut Vec<String>) {
        found.push(word.to_string());
        self.nodes.mark(node, "path");
        self.marked.push(node);
    }

    fn create(&mut self, letter: u8) -> Node {
        self.ends_word.push(false);
        self.nodes.create_labelled(letter, &(letter as char).to_string())
    }

    /// Found words go back to being plain word ends.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "done");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = TernarySearchTree::new(t);
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(word);
            }
            "contains" => {
                tree.contains(word);
            }
            "with_prefix" => {
                tree.with_prefix(word);
            }
            _ => {}
        }
    }
}
