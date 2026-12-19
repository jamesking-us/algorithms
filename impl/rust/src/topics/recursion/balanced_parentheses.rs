//! Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//!
//! Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
//! With `prune` false the second rule becomes "while fewer than n have been closed", and every
//! complete string has to be checked at the end instead.

use algoviz::prelude::*;

struct Generator<'a> {
    n: i64,
    prune: bool,
    prefix: TracedText, // the string built so far, edited in place
    tree: TracedNodes,  // one node per prefix tried: "(" to the left, ")" to the right
    t: &'a Tracer,
    found: Vec<String>,
}

impl Generator<'_> {
    fn generate(&mut self, node: Node, opened: i64, closed: i64) {
        self.t.enter("generate", &[("open", opened.into()), ("close", closed.into())]);
        if opened + closed == 2 * self.n {
            if self.prune || self.balanced() {
                self.tree.mark(node, "done");
                self.found.push(self.prefix.as_str().to_string());
                self.t.set("found", self.found.len());
            } else {
                self.tree.mark(node, "rejected");
            }
            self.t.exit();
            return;
        }
        if opened < self.n {
            self.extend(node, '(', opened + 1, closed);
        }
        let limit = if self.prune { opened } else { self.n };
        if closed < limit {
            self.extend(node, ')', opened, closed + 1);
        }
        self.t.exit();
    }

    /// Append the bracket, explore everything that follows it, then take it off again.
    fn extend(&mut self, node: Node, bracket: char, opened: i64, closed: i64) {
        let child = self.tree.create_labelled(0, &bracket.to_string());
        if bracket == '(' {
            self.tree.set_left(node, child);
        } else {
            self.tree.set_right(node, child);
        }
        self.prefix.append(&bracket.to_string());
        self.generate(child, opened, closed);
        self.prefix.remove(self.prefix.size() - 1, 1); // backtrack
    }

    /// Read the string left to right: is no ")" ever without an earlier "(" to match?
    fn balanced(&self) -> bool {
        let mut depth = 0;
        for i in 0..self.prefix.size() {
            depth += if self.prefix.get(i) == '(' { 1 } else { -1 };
            if depth < 0 {
                return false;
            }
        }
        true
    }
}

/// Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")").
fn balanced_parentheses(n: i64, prune: bool, t: &Tracer) -> Vec<String> {
    let prefix = t.text("prefix", "");
    let mut tree = t.nodes("choices", "tree");
    let root = tree.create_labelled(0, "*");
    let mut generator = Generator { n, prune, prefix, tree, t, found: Vec::new() };
    generator.generate(root, 0, 0);
    generator.found
}

pub fn run(input: &Json, t: &Tracer) {
    let prune = if input.contains("prune") { input["prune"].as_bool() } else { true };
    balanced_parentheses(input["n"].as_i64(), prune, t);
}
