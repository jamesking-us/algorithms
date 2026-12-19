//! A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.

use algoviz::prelude::*;

/// The Cartesian tree of an array of integers.
///
/// The root holds the smallest value. The values to its left in the array form its left
/// subtree and those to its right its right subtree, built the same way. So the tree is a
/// min-heap by value and, by position, a search tree: an in-order walk reads the array.
/// Node i stands for position i (nodes are created in order, so a node's id is its position).
struct CartesianTree {
    t: Tracer,
    values: TracedArray,
    nodes: TracedNodes,
    stack: TracedStack<i64>,
    at: Vec<Node>, // the node for each position
    root: Option<Node>,
    marked: Vec<Node>, // nodes the last query marked
}

impl CartesianTree {
    fn new(t: &Tracer, values: Vec<i64>) -> CartesianTree {
        let values = t.array("values", values);
        let nodes = t.nodes("tree", "tree");
        let stack = t.stack("stack");
        let mut tree =
            CartesianTree { t: t.clone(), values, nodes, stack, at: Vec::new(), root: None, marked: Vec::new() };
        t.legend("frontier", "On the stack");
        tree.build();
        tree
    }

    /// The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range.
    fn range_min(&mut self, lo: i64, hi: i64) -> i64 {
        for &node in &self.marked {
            self.nodes.mark(node, "done");
        }
        self.marked.clear();
        self.values.range("query", lo, hi);
        let mut node = self.root.unwrap();
        let mut position = node.id() as i64;
        while position < lo || position > hi {
            self.nodes.pointer("cur", node);
            self.nodes.mark(node, "rejected");
            self.marked.push(node);
            // the whole range lies on one side
            node = if position < lo { self.nodes.right(node) } else { self.nodes.left(node) }.unwrap();
            position = node.id() as i64;
        }
        self.nodes.pointer("cur", node);
        let smallest = self.nodes.value(node);
        self.nodes.mark(node, "path");
        self.marked.push(node);
        self.t.set("min", smallest);
        self.nodes.drop("cur");
        smallest
    }

    /// Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child.
    fn build(&mut self) {
        for i in 0..self.values.size() as i64 {
            self.values.pointer("i", i);
            let value = self.values.get(i);
            let node = self.nodes.create(value);
            self.at.push(node);
            // Every spine node with a larger value belongs below the new node: pop them.
            let mut last: i64 = -1; // the last position popped: the top of the new node's left subtree
            while !self.stack.is_empty() && self.values.less(i, self.stack.top()) {
                last = self.stack.pop();
                self.nodes.mark(self.at[last as usize], "done"); // off the spine: its subtree is final
            }
            if self.stack.is_empty() {
                self.root = Some(node); // smaller than everything so far
                self.nodes.pointer("root", node);
            } else {
                let top = self.at[self.stack.top() as usize];
                self.nodes.set_right(top, node);
            }
            if last >= 0 {
                self.nodes.set_left(node, self.at[last as usize]);
            }
            self.stack.push(i);
            self.nodes.mark(node, "frontier");
        }
        self.values.pointer("i", -1);
        self.t.note("Every value is in. The nodes left on the stack are the right spine, from the root down");
        while !self.stack.is_empty() {
            let position = self.stack.pop();
            self.nodes.mark(self.at[position as usize], "done");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = CartesianTree::new(t, input["values"].as_i64_vec());
    for query in input["queries"].as_array() {
        tree.range_min(query[0].as_i64(), query[1].as_i64());
    }
}
