//! A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.

use algoviz::prelude::*;

const ALPHABET: &[u8] = b"abcdefghijklmnopqrstuvwxyz";

/// How many leading letters two strings share.
fn common_prefix(a: &str, b: &str) -> usize {
    let (a, b) = (a.as_bytes(), b.as_bytes());
    let mut count = 0;
    while count < a.len() && count < b.len() && a[count] == b[count] {
        count += 1;
    }
    count
}

/// Stores words: non-empty strings of lowercase letters.
///
/// Every link carries one or more letters, and the links out of one node all begin with
/// different letters. Apart from the root, a node exists only where a word ends or where
/// two or more words part: no node is there just to pass one letter on.
struct RadixTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Node,
    ends_word: Vec<bool>,     // does a word end at this node? By node id.
    labels: Vec<Vec<String>>, // by node id: the label of the link that starts with each letter, or ""
    marked: Vec<Node>,        // word ends still marked by the last prefix query
    inside: String,           // set by walk: the label of the link that the text ended inside, or ""
    beyond: String,           // set by walk: the letters of that link that lie beyond the end of the text
}

impl RadixTree {
    fn new(t: &Tracer) -> RadixTree {
        let mut nodes = t.nodes("tree", "tree");
        // The root: a node with no links, made as `create` makes every other one.
        let root = nodes.create_labelled(0, "·");
        RadixTree {
            t: t.clone(),
            nodes,
            root,
            ends_word: vec![false],
            labels: vec![vec![String::new(); ALPHABET.len()]],
            marked: Vec::new(),
            inside: String::new(),
            beyond: String::new(),
        }
    }

    /// Add a word. Returns false if it was already there.
    fn insert(&mut self, word: &str) -> bool {
        self.clear_marks();
        self.t.note(format!("Insert \"{word}\""));
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        let mut done = 0;
        while done < word.len() {
            self.progress(word, done);
            let rest = &word[done..];
            let label = self.label_for(cur, rest.as_bytes()[0]).to_string();
            if label.is_empty() {
                // Nothing below starts with the next letter: the whole rest becomes one new link.
                let leaf = self.create();
                self.link(cur, rest, leaf);
                cur = leaf;
                done = word.len();
            } else {
                let shared = common_prefix(&label, rest);
                let mut child = self.nodes.child(cur, &label).unwrap();
                if shared < label.len() {
                    child = self.split(cur, &label, shared, rest);
                }
                cur = child;
                done += shared;
            }
            self.nodes.pointer("cur", cur);
        }
        self.progress(word, done);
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
        self.t.note(format!("Search for the word \"{word}\""));
        let end = self.walk(word);
        let mut found = false;
        if let Some(end) = end {
            if !self.inside.is_empty() {
                self.t.note(format!(
                    "\"{word}\" ends inside the link \"{}\", where there is no node: it is not stored",
                    self.inside
                ));
            } else if self.ends_word[end.id()] {
                found = true;
                self.t.note(format!("A word ends here: \"{word}\" is stored"));
            } else {
                self.t.note(format!("No word ends here: \"{word}\" is only the start of longer words"));
            }
        }
        self.nodes.drop("cur");
        found
    }

    /// Every stored word that begins with this prefix, in alphabetical order.
    fn starts_with(&mut self, prefix: &str) -> Vec<String> {
        self.clear_marks();
        self.t.note(format!("Find the words that start with \"{prefix}\""));
        self.t.set("found", "nothing");
        let mut found = Vec::new();
        if let Some(top) = self.walk(prefix) {
            if !self.inside.is_empty() {
                self.nodes.pointer("cur", top);
                self.t.note(format!(
                    "\"{prefix}\" ended inside the link \"{}\" above this node: every word at or below it starts with \"{prefix}\"",
                    self.inside
                ));
            } else {
                self.t.note(format!("Every word at or below this node starts with \"{prefix}\""));
            }
            let text = format!("{prefix}{}", self.beyond);
            self.collect(top, &text, &mut found);
        }
        self.nodes.drop("cur");
        found
    }

    /// Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node.
    fn split(&mut self, above: Node, label: &str, shared: usize, rest: &str) -> Node {
        let head = &label[..shared];
        let tail = &label[shared..];
        if shared == rest.len() {
            self.t.note(format!(
                "\"{rest}\" ends inside the link \"{label}\": split it into \"{head}\" and \"{tail}\" to make a node where the word ends"
            ));
        } else {
            self.t.note(format!(
                "The link \"{label}\" and \"{rest}\" part after \"{head}\": split it into \"{head}\" and \"{tail}\""
            ));
        }
        let below = self.nodes.child(above, label).unwrap();
        let middle = self.create();
        self.link(middle, tail, below);
        self.nodes.set_child(above, label, None);
        self.link(above, head, middle);
        middle
    }

    /// Follow `text` down from the root.
    ///
    /// Returns the node where it ends. If it ends inside a link, returns the node below that
    /// link, and leaves the link's label in `inside` and its unused letters in `beyond`.
    /// Returns None if the tree parts from the text.
    fn walk(&mut self, text: &str) -> Option<Node> {
        self.inside.clear();
        self.beyond.clear();
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        let mut done = 0;
        while done < text.len() {
            self.progress(text, done);
            let rest = &text[done..];
            let label = self.label_for(cur, rest.as_bytes()[0]).to_string();
            if label.is_empty() {
                self.t.note(format!(
                    "No link below this node starts with \"{}\": nothing stored starts with \"{text}\"",
                    &rest[..1]
                ));
                return None;
            }
            let shared = common_prefix(&label, rest);
            if shared < label.len() && shared < rest.len() {
                self.t.note(format!(
                    "The link \"{label}\" and \"{rest}\" part after \"{}\": nothing stored starts with \"{text}\"",
                    &label[..shared]
                ));
                return None;
            }
            cur = self.nodes.child(cur, &label).unwrap();
            if shared < label.len() {
                self.beyond = label[shared..].to_string();
                self.inside = label;
                done = text.len();
            } else {
                done += shared;
                self.nodes.pointer("cur", cur);
            }
        }
        self.progress(text, done);
        Some(cur)
    }

    /// Visit the subtree under `node`, whose path spells `text`, and add its words to `found` in order.
    fn collect(&mut self, node: Node, text: &str, found: &mut Vec<String>) {
        if self.ends_word[node.id()] {
            found.push(text.to_string());
            self.nodes.mark(node, "path");
            self.marked.push(node);
            self.t.set("found", found.join(", "));
        }
        for &letter in ALPHABET {
            let label = self.label_for(node, letter).to_string();
            if !label.is_empty() {
                let below = self.nodes.child(node, &label).unwrap();
                self.nodes.pointer("cur", below);
                self.collect(below, &format!("{text}{label}"), found);
            }
        }
    }

    /// A new node with no links.
    fn create(&mut self) -> Node {
        self.ends_word.push(false);
        self.labels.push(vec![String::new(); ALPHABET.len()]);
        self.nodes.create_labelled(0, "·")
    }

    /// The label of the link below `node` that starts with `letter`, or "" if there is none.
    fn label_for(&self, node: Node, letter: u8) -> &str {
        &self.labels[node.id()][(letter - b'a') as usize]
    }

    /// Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter.
    fn link(&mut self, above: Node, label: &str, below: Node) {
        self.labels[above.id()][(label.as_bytes()[0] - b'a') as usize] = label.to_string();
        self.nodes.set_child(above, label, below);
    }

    /// Show how much of the text has been matched: a bar stands between the matched letters and the rest.
    fn progress(&self, text: &str, done: usize) {
        self.t.set("matched", format!("{}|{}", &text[..done], &text[done..]));
    }

    /// Turn the word ends that the last prefix query marked back into plain word ends.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "done");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = RadixTree::new(t);
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(word);
            }
            "contains" => {
                tree.contains(word);
            }
            "starts_with" => {
                tree.starts_with(word);
            }
            _ => {}
        }
    }
}
