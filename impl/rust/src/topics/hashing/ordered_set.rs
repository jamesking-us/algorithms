//! An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".

use algoviz::prelude::*;

/// A set of integers kept in a binary search tree.
///
/// A hash set can only say whether a key is present. This one can also find the smallest
/// and largest keys, the nearest key on either side of a value, and every key in a range.
struct OrderedSet {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    count: usize,
    shown: Vec<Node>, // nodes marked by the last range query
    best_shown: bool,
}

impl OrderedSet {
    fn new(t: &Tracer) -> OrderedSet {
        OrderedSet {
            t: t.clone(),
            nodes: t.nodes("tree", "tree"),
            root: None,
            count: 0,
            shown: Vec::new(),
            best_shown: false,
        }
    }

    /// Add a key. Returns false if it was already there.
    fn add(&mut self, key: i64) -> bool {
        self.tidy();
        let Some(mut cur) = self.root else {
            let root = self.nodes.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            self.count += 1;
            return true;
        };
        loop {
            self.nodes.pointer("cur", cur);
            let here = self.nodes.value(cur);
            if key == here {
                self.nodes.drop("cur");
                return false;
            }
            if key < here {
                match self.nodes.left(cur) {
                    Some(left) => cur = left,
                    None => {
                        let node = self.nodes.create(key);
                        self.nodes.set_left(cur, node);
                        break;
                    }
                }
            } else {
                match self.nodes.right(cur) {
                    Some(right) => cur = right,
                    None => {
                        let node = self.nodes.create(key);
                        self.nodes.set_right(cur, node);
                        break;
                    }
                }
            }
        }
        self.nodes.drop("cur");
        self.count += 1;
        true
    }

    fn contains(&mut self, key: i64) -> bool {
        self.tidy();
        let mut cur = self.root;
        let mut found = false;
        while let Some(node) = cur {
            if found {
                break;
            }
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                found = true;
            } else if key < here {
                cur = self.nodes.left(node);
            } else {
                cur = self.nodes.right(node);
            }
        }
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        found
    }

    /// The smallest key: keep going left. Empty if the set is empty.
    fn first(&mut self) -> Option<i64> {
        self.tidy();
        let mut cur = self.root?;
        self.nodes.pointer("cur", cur);
        while let Some(left) = self.nodes.left(cur) {
            cur = left;
            self.nodes.pointer("cur", cur);
        }
        let key = self.nodes.value(cur);
        self.nodes.drop("cur");
        Some(key)
    }

    /// The largest key: keep going right. Empty if the set is empty.
    fn last(&mut self) -> Option<i64> {
        self.tidy();
        let mut cur = self.root?;
        self.nodes.pointer("cur", cur);
        while let Some(right) = self.nodes.right(cur) {
            cur = right;
            self.nodes.pointer("cur", cur);
        }
        let key = self.nodes.value(cur);
        self.nodes.drop("cur");
        Some(key)
    }

    /// The largest key that is x or smaller, or empty if every key is larger.
    fn floor(&mut self, x: i64) -> Option<i64> {
        self.tidy();
        let mut best: Option<Node> = None;
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if here > x {
                cur = self.nodes.left(node); // too large, and so is everything to its right
            } else {
                // Small enough. Anything better is larger than this key, so it is to the right.
                best = Some(node);
                self.nodes.pointer("best", node);
                self.best_shown = true;
                if here == x {
                    break;
                }
                cur = self.nodes.right(node);
            }
        }
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        best.map(|best| self.nodes.peek(best))
    }

    /// The smallest key that is x or larger, or empty if every key is smaller.
    fn ceiling(&mut self, x: i64) -> Option<i64> {
        self.tidy();
        let mut best: Option<Node> = None;
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if here < x {
                cur = self.nodes.right(node); // too small, and so is everything to its left
            } else {
                // Large enough. Anything better is smaller than this key, so it is to the left.
                best = Some(node);
                self.nodes.pointer("best", node);
                self.best_shown = true;
                if here == x {
                    break;
                }
                cur = self.nodes.left(node);
            }
        }
        if self.root.is_some() {
            self.nodes.drop("cur");
        }
        best.map(|best| self.nodes.peek(best))
    }

    /// Append every key from low to high, in increasing order, to the output.
    fn range(&mut self, low: i64, high: i64, out: &mut TracedList) {
        self.tidy();
        self.collect(self.root, low, high, out);
    }

    /// Take down what the previous query left on screen.
    fn tidy(&mut self) {
        if self.best_shown {
            self.nodes.drop("best");
            self.best_shown = false;
        }
        for &node in &self.shown {
            self.nodes.mark(node, "idle");
        }
        self.shown.clear();
    }

    fn collect(&mut self, node: Option<Node>, low: i64, high: i64, out: &mut TracedList) {
        let Some(node) = node else {
            return;
        };
        self.t.enter("collect", &[("node", self.nodes.peek(node).into())]);
        let here = self.nodes.value(node);
        if low < here {
            self.collect(self.nodes.left(node), low, high, out); // the left subtree may hold keys in the range
        }
        if low <= here && here <= high {
            out.append(here);
            self.nodes.mark(node, "path");
            self.shown.push(node);
        }
        if here < high {
            self.collect(self.nodes.right(node), low, high, out); // and so may the right
        }
        self.t.exit();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut keys = OrderedSet::new(t);
    let mut result: Option<TracedList> = None;
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "add" => {
                keys.add(operation[1].as_i64());
            }
            "contains" => {
                keys.contains(operation[1].as_i64());
            }
            "first" => match keys.first() {
                Some(key) => t.note(format!("The smallest key is {key}")),
                None => t.note("The set is empty"),
            },
            "last" => match keys.last() {
                Some(key) => t.note(format!("The largest key is {key}")),
                None => t.note("The set is empty"),
            },
            "floor" => {
                let x = operation[1].as_i64();
                match keys.floor(x) {
                    Some(key) => t.note(format!("The largest key that is {x} or smaller is {key}")),
                    None => t.note(format!("No key is {x} or smaller")),
                }
            }
            "ceiling" => {
                let x = operation[1].as_i64();
                match keys.ceiling(x) {
                    Some(key) => t.note(format!("The smallest key that is {x} or larger is {key}")),
                    None => t.note(format!("No key is {x} or larger")),
                }
            }
            "range" => {
                let result = result.get_or_insert_with(|| t.list("result"));
                let low = operation[1].as_i64();
                let high = operation[2].as_i64();
                keys.range(low, high, result);
            }
            _ => {}
        }
    }
}
