//! A trie: a tree of letters in which the path from the root to a node spells a prefix.

use algoviz::prelude::*;

/// Stores words: non-empty strings of lowercase letters.
struct Trie {
    t: Tracer,
    nodes: TracedNodes,
    root: Node,
    ends_word: Vec<bool>, // does a word end at this node? By node id.
}

impl Trie {
    fn new(t: &Tracer) -> Trie {
        let mut nodes = t.nodes("trie", "tree");
        let root = nodes.create_labelled(0, "·");
        Trie { t: t.clone(), nodes, root, ends_word: vec![false] }
    }

    /// Add a word. Returns false if it was already there.
    fn insert(&mut self, word: &str) -> bool {
        self.t.note(format!("Insert \"{word}\""));
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        for ch in word.chars() {
            let letter = ch.to_string();
            let child = match self.nodes.child(cur, &letter) {
                Some(child) => child,
                None => {
                    let child = self.nodes.create_labelled(0, &letter);
                    self.ends_word.push(false);
                    self.nodes.set_child(cur, &letter, child);
                    child
                }
            };
            cur = child;
            self.nodes.pointer("cur", cur);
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
        self.t.note(format!("Search for the word \"{word}\""));
        let end = self.walk(word);
        let found = end.is_some_and(|end| self.ends_word[end.id()]);
        if found {
            self.t.note(format!("A word ends here: \"{word}\" is stored"));
        } else if end.is_some() {
            self.t.note(format!("No word ends here: \"{word}\" is only the start of longer words"));
        }
        self.nodes.drop("cur");
        found
    }

    /// Does any stored word begin with this prefix?
    fn starts_with(&mut self, prefix: &str) -> bool {
        self.t.note(format!("Search for the prefix \"{prefix}\""));
        let end = self.walk(prefix);
        if end.is_some() {
            self.t.note(format!("Every letter was matched: at least one word starts with \"{prefix}\""));
        }
        self.nodes.drop("cur");
        end.is_some()
    }

    /// Follow the letters of `text` down from the root. Returns the node reached, or None.
    fn walk(&mut self, text: &str) -> Option<Node> {
        let mut cur = self.root;
        self.nodes.pointer("cur", cur);
        for ch in text.chars() {
            let letter = ch.to_string();
            let Some(child) = self.nodes.child(cur, &letter) else {
                self.t.note(format!("No \"{letter}\" below this node: nothing stored starts with \"{text}\""));
                return None;
            };
            cur = child;
            self.nodes.pointer("cur", cur);
        }
        Some(cur)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut trie = Trie::new(t);
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "insert" => {
                trie.insert(word);
            }
            "contains" => {
                trie.contains(word);
            }
            "starts_with" => {
                trie.starts_with(word);
            }
            _ => {}
        }
    }
}
