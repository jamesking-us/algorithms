//! A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.

use std::collections::BTreeMap;

use algoviz::prelude::*;

/// A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.
///
/// Two trees meld in one comparison: the root with the larger key becomes the first child of
/// the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
/// meld its children back into one tree, which it does in two passes: meld them in pairs from
/// left to right, then meld the results from right to left. The tree hangs under the head H;
/// while the root is being replaced, the trees waiting to be melded hang there side by side.
struct PairingHeap {
    t: Tracer,
    nodes: TracedNodes,
    head: Node,
    root: Option<Node>,
    parent: Vec<Option<Node>>,   // by node number
    by_key: BTreeMap<i64, Node>, // to find the node an operation names
    size: i64,
}

impl PairingHeap {
    fn new(t: &Tracer, mut nodes: TracedNodes) -> PairingHeap {
        let head = nodes.create_labelled(0, "H");
        PairingHeap {
            t: t.clone(),
            nodes,
            head,
            root: None,
            parent: vec![None], // the head's own entry
            by_key: BTreeMap::new(),
            size: 0,
        }
    }

    /// A new key is a tree of one node: meld it with the root.
    fn insert(&mut self, key: i64) {
        let node = self.nodes.create(key);
        self.parent.push(None);
        self.by_key.insert(key, node);
        match self.root {
            None => self.set_root(Some(node)),
            Some(root) => {
                self.nodes.set_children(self.head, vec![root, node]);
                let melded = self.meld(root, node);
                self.set_root(Some(melded));
            }
        }
        self.size += 1;
        self.t.set("size", self.size);
    }

    /// Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root.
    fn decrease_key(&mut self, key: i64, smaller: i64) {
        let x = self.by_key.remove(&key).unwrap();
        self.by_key.insert(smaller, x);
        self.nodes.set_value(x, smaller);
        let Some(p) = self.parent[x.id()] else {
            return; // the root only gets smaller: the order holds
        };
        self.t.note(format!("Cut {smaller} from its parent {} and meld it with the root", self.nodes.peek(p)));
        let siblings: Vec<Node> = self.nodes.children(p).iter().copied().filter(|&child| child != x).collect();
        self.nodes.set_children(p, siblings);
        self.parent[x.id()] = None;
        let root = self.root.unwrap();
        self.nodes.set_children(self.head, vec![root, x]);
        let melded = self.meld(root, x);
        self.set_root(Some(melded));
    }

    /// Remove the root, then meld its children back into one tree in two passes.
    fn extract_min(&mut self) -> Option<i64> {
        let Some(top) = self.root else {
            self.t.note("The heap is empty: nothing to extract");
            return None;
        };
        let key = self.nodes.peek(top);
        self.t.set("extracted", key);
        self.by_key.remove(&key);
        let trees = self.nodes.children(top).to_vec();
        self.nodes.set_children(top, Vec::new());
        self.nodes.set_children(self.head, trees.clone());
        self.nodes.free(top);
        for &tree in &trees {
            self.parent[tree.id()] = None;
        }
        self.size -= 1;
        self.t.set("size", self.size);
        if trees.len() <= 1 {
            self.set_root(trees.first().copied()); // nothing to pair
            return Some(key);
        }

        // First pass, left to right: meld the first two trees, then the next two, and so on.
        self.t.note(format!("First pass: meld the {} subtrees in pairs, from left to right", trees.len()));
        let mut paired: Vec<Node> = Vec::new();
        let mut i = 0;
        while i + 1 < trees.len() {
            self.nodes.pointer("a", trees[i]);
            self.nodes.pointer("b", trees[i + 1]);
            let melded = self.meld(trees[i], trees[i + 1]);
            paired.push(melded);
            let mut waiting = paired.clone();
            waiting.extend_from_slice(&trees[i + 2..]);
            self.nodes.set_children(self.head, waiting);
            i += 2;
        }
        if i < trees.len() {
            paired.push(trees[i]); // an odd one out waits for the second pass
        }
        self.nodes.drop("a");
        self.nodes.drop("b");

        // Second pass, right to left: meld each tree into the one built from those after it.
        self.t.note(format!("Second pass: meld the {} trees into one, from right to left", paired.len()));
        let mut whole = paired.pop().unwrap();
        while let Some(&next) = paired.last() {
            self.nodes.pointer("a", next);
            self.nodes.pointer("b", whole);
            paired.pop();
            whole = self.meld(next, whole);
            let mut waiting = paired.clone();
            waiting.push(whole);
            self.nodes.set_children(self.head, waiting);
        }
        self.nodes.drop("a");
        self.nodes.drop("b");
        self.set_root(Some(whole));
        Some(key)
    }

    /// Two trees become one: the root with the larger key becomes the first child of the other.
    fn meld(&mut self, mut a: Node, mut b: Node) -> Node {
        let a_key = self.nodes.value(a);
        let b_key = self.nodes.value(b);
        if b_key < a_key {
            std::mem::swap(&mut a, &mut b);
        }
        let mut children = vec![b];
        children.extend_from_slice(self.nodes.children(a));
        self.nodes.set_children(a, children);
        self.parent[b.id()] = Some(a);
        a
    }

    fn set_root(&mut self, root: Option<Node>) {
        self.root = root;
        match root {
            None => self.nodes.set_children(self.head, Vec::new()),
            Some(root) => self.nodes.set_children(self.head, vec![root]),
        }
        self.nodes.pointer("root", root);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let nodes = t.nodes("heap", "tree");
    let mut heap = PairingHeap::new(t, nodes);
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => heap.insert(operation[1].as_i64()),
            "extract_min" => {
                heap.extract_min();
            }
            "decrease" => heap.decrease_key(operation[1].as_i64(), operation[2].as_i64()),
            _ => {}
        }
    }
}
