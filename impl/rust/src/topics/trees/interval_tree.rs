//! An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.

use algoviz::prelude::*;

const LOW: usize = 0; // where a node keeps the two ends of its interval
const HIGH: usize = 1;

/// How an interval is written in captions.
fn show(low: i64, high: i64) -> String {
    format!("[{low}, {high}]")
}

/// Closed intervals `[low, high]` of integers, with queries for the ones that overlap a given interval.
///
/// The tree is a binary search tree ordered by `low` (and by `high` among equal lows). Each
/// node also stores `max`: the largest `high` among the intervals in its subtree. That one
/// number lets a query rule out a whole subtree without looking inside it.
///
/// Nothing here rebalances the tree: the intervals are expected in an order that keeps it
/// shallow. A real one adds `max` to a red-black tree and repairs it in every rotation.
struct IntervalTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    maxes: Vec<i64>,   // the largest end point in each node's subtree, by node id
    marked: Vec<Node>, // nodes still marked by the last query
}

impl IntervalTree {
    fn new(t: &Tracer) -> IntervalTree {
        IntervalTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None, maxes: Vec::new(), marked: Vec::new() }
    }

    /// Add an interval as a leaf and raise `max` on the way back up. False if it was already there.
    fn insert(&mut self, low: i64, high: i64) -> bool {
        self.clear_marks();
        if self.root.is_none() {
            let root = self.create(low, high);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        let mut path: Vec<Node> = Vec::new();
        let mut goes_left = false;
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let start = self.nodes.key(node, LOW);
            let end = self.nodes.peek_key(node, HIGH);
            if low == start && high == end {
                self.nodes.drop("cur");
                return false;
            }
            path.push(node);
            goes_left = low < start || (low == start && high < end);
            cur = if goes_left { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        let node = self.create(low, high);
        let last = *path.last().unwrap();
        if goes_left {
            self.nodes.set_left(last, node);
        } else {
            self.nodes.set_right(last, node);
        }
        self.nodes.drop("cur");

        // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
        while let Some(&above) = path.last() {
            if self.max_of(above) >= high {
                break;
            }
            path.pop();
            self.maxes[above.id()] = high;
            self.nodes.note(above, format!("max {high}"));
        }
        true
    }

    /// One stored interval that overlaps `[low, high]`, or None. A single walk down the tree.
    fn find_overlap(&mut self, low: i64, high: i64) -> Option<Node> {
        self.clear_marks();
        self.root?;
        self.t.set("query", show(low, high));
        let mut cur = self.root;
        let mut found: Option<Node> = None;
        while let Some(node) = cur {
            if found.is_some() {
                break;
            }
            self.nodes.pointer("cur", node);
            let start = self.nodes.key(node, LOW);
            let end = self.nodes.key(node, HIGH);
            let left = self.nodes.left(node);
            let right = self.nodes.right(node);
            if start <= high && low <= end {
                found = Some(node);
            } else if left.is_some_and(|left| self.max_of(left) >= low) {
                // Something on the left ends at or after `low`. If even that does not overlap, it starts
                // after `high`, and everything on the right starts later still.
                if let Some(right) = right {
                    self.t.note(format!(
                        "The left subtree reaches {}, as far as the query: if nothing there overlaps, nothing on the right can, so the right subtree is skipped",
                        self.max_of(left.unwrap())
                    ));
                    self.reject(right);
                }
                cur = left;
            } else {
                if let Some(left) = left {
                    self.t.note(format!(
                        "The left subtree reaches only {}: every interval there ends before {low}, so the whole subtree is skipped",
                        self.max_of(left)
                    ));
                    self.reject(left);
                }
                cur = right;
            }
        }
        match found {
            Some(node) => {
                self.t.note(format!(
                    "{} overlaps {}",
                    show(self.nodes.peek_key(node, LOW), self.nodes.peek_key(node, HIGH)),
                    show(low, high)
                ));
                self.accept(node);
            }
            None => self.t.note(format!("The walk fell off the tree: nothing overlaps {}", show(low, high))),
        }
        self.nodes.drop("cur");
        found
    }

    /// Every stored interval that overlaps `[low, high]`, in increasing order of `low`.
    fn find_all(&mut self, low: i64, high: i64) -> Vec<Node> {
        self.clear_marks();
        let mut found = Vec::new();
        if self.root.is_none() {
            return found;
        }
        self.t.set("query", show(low, high));
        self.collect(self.root, low, high, &mut found);
        self.nodes.drop("cur");
        self.t.set("overlaps", found.len());
        found
    }

    fn max_of(&self, node: Node) -> i64 {
        self.maxes[node.id()]
    }

    /// Add the overlapping intervals of this subtree to `found`, in order, skipping what cannot overlap.
    fn collect(&mut self, node: Option<Node>, low: i64, high: i64, found: &mut Vec<Node>) {
        let Some(node) = node else {
            return;
        };
        if self.max_of(node) < low {
            self.t.note(format!(
                "The subtree under {} reaches only {}: every interval in it ends before {low}, so it is skipped",
                show(self.nodes.peek_key(node, LOW), self.nodes.peek_key(node, HIGH)),
                self.max_of(node)
            ));
            self.reject(node);
            return;
        }
        self.collect(self.nodes.left(node), low, high, found);
        self.nodes.pointer("cur", node);
        let start = self.nodes.key(node, LOW);
        let end = self.nodes.key(node, HIGH);
        if start <= high && low <= end {
            self.accept(node);
            found.push(node);
        }
        if start <= high {
            self.collect(self.nodes.right(node), low, high, found);
        } else if let Some(right) = self.nodes.right(node) {
            self.t.note(format!(
                "{} starts after {high}, and everything to its right starts later still: the right subtree is skipped",
                show(start, end)
            ));
            self.reject(right);
        }
    }

    /// A new leaf holding the two ends of its interval. The largest end point below it is its own.
    fn create(&mut self, low: i64, high: i64) -> Node {
        self.maxes.push(high);
        let node = self.nodes.create_keys(vec![low, high]);
        self.nodes.note(node, format!("max {high}"));
        node
    }

    /// Mark a node whose interval is part of the answer.
    fn accept(&mut self, node: Node) {
        self.nodes.mark(node, "path");
        self.marked.push(node);
    }

    /// Mark the top of a subtree that a query ruled out without entering it.
    fn reject(&mut self, node: Node) {
        self.nodes.mark(node, "rejected");
        self.marked.push(node);
    }

    /// Remove the marks the last query left.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = IntervalTree::new(t);
    for operation in input["operations"].as_array() {
        let low = operation[1].as_i64();
        let high = operation[2].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(low, high);
            }
            "find_overlap" => {
                tree.find_overlap(low, high);
            }
            "find_all" => {
                tree.find_all(low, high);
            }
            _ => {}
        }
    }
}
