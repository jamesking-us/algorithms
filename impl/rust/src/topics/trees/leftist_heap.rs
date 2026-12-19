//! A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.

use algoviz::prelude::*;

/// The nodes of every heap that may merge, and the null path length of each, by node number.
struct Pool {
    nodes: TracedNodes,
    npl: Vec<i64>,
}

/// A min-heap of integers as a heap-ordered binary tree that leans to the left.
///
/// The null path length of a node, npl, is the number of links on the shortest path from it
/// down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
/// In a leftist heap no node's left child has a smaller npl than its right child. So the
/// right spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation
/// is a merge, and a merge walks down the two right spines only. On screen, each right
/// subtree is cut off while it is merged, so the heaps waiting to be merged stand apart.
struct LeftistHeap {
    t: Tracer,
    name: String,
    pointer: String,
    root: Option<Node>,
    size: i64,
}

impl LeftistHeap {
    /// `name` labels the numbers shown, and `pointer` the tag on the root.
    fn new(t: &Tracer, name: &str, pointer: &str) -> LeftistHeap {
        LeftistHeap { t: t.clone(), name: name.to_string(), pointer: pointer.to_string(), root: None, size: 0 }
    }

    /// A new key is a heap of one node: merge it in.
    fn insert(&mut self, pool: &mut Pool, key: i64) {
        let node = pool.nodes.create(key);
        pool.npl.push(0);
        pool.nodes.note(node, "npl=0");
        self.root = self.merge(pool, self.root, Some(node));
        self.size += 1;
        self.show(pool);
    }

    /// Remove the root, the smallest key, and merge its two subtrees.
    fn extract_min(&mut self, pool: &mut Pool) -> Option<i64> {
        let Some(top) = self.root else {
            self.t.note("The heap is empty: nothing to extract");
            return None;
        };
        let key = pool.nodes.peek(top);
        self.t.set("extracted", key);
        let left = pool.nodes.left(top);
        let right = pool.nodes.right(top);
        pool.nodes.free(top);
        self.root = self.merge(pool, left, right);
        self.size -= 1;
        self.show(pool);
        Some(key)
    }

    /// Take in every key of another heap, with one merge.
    fn unite(&mut self, pool: &mut Pool, other: &mut LeftistHeap) {
        self.t.note(format!("Merge the two heaps, {} and {} keys, along their right spines", self.size, other.size));
        pool.nodes.drop(&other.pointer);
        self.root = self.merge(pool, self.root, other.root);
        self.size += other.size;
        other.root = None;
        other.size = 0;
        self.t.set(format!("size of {}", other.name), Json::Null);
        self.t.set(format!("right spine of {}", other.name), Json::Null);
        self.show(pool);
    }

    fn null_path_length(pool: &Pool, node: Option<Node>) -> i64 {
        match node {
            None => -1,
            Some(node) => pool.npl[node.id()],
        }
    }

    /// Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap.
    fn merge(&self, pool: &mut Pool, a: Option<Node>, b: Option<Node>) -> Option<Node> {
        let Some(mut a) = a else {
            return b;
        };
        let Some(mut b) = b else {
            return Some(a);
        };
        self.t.enter("merge", &[("a", pool.nodes.peek(a).into()), ("b", pool.nodes.peek(b).into())]);
        let a_key = pool.nodes.value(a);
        let b_key = pool.nodes.value(b);
        if b_key < a_key {
            std::mem::swap(&mut a, &mut b); // a is the root with the smaller key
        }
        let rest = pool.nodes.right(a);
        if rest.is_some() {
            pool.nodes.set_right(a, None); // cut the right subtree off: it merges with b, and the result hangs here
        }
        let merged = self.merge(pool, rest, Some(b));
        if Self::null_path_length(pool, pool.nodes.left(a)) < Self::null_path_length(pool, merged) {
            self.t.note(format!(
                "Under {} the merged heap has the larger npl: it goes on the left, and the left child moves right",
                pool.nodes.peek(a)
            ));
            let left = pool.nodes.left(a);
            pool.nodes.set_left(a, merged);
            if let Some(left) = left {
                pool.nodes.set_right(a, left);
            }
        } else {
            pool.nodes.set_right(a, merged);
        }
        let npl = Self::null_path_length(pool, pool.nodes.right(a)) + 1;
        if npl != pool.npl[a.id()] {
            pool.npl[a.id()] = npl;
            pool.nodes.note(a, format!("npl={npl}"));
        }
        self.t.exit();
        Some(a)
    }

    /// Point at the root, and show the size and the length of the right spine.
    fn show(&self, pool: &Pool) {
        pool.nodes.pointer(&self.pointer, self.root);
        let mut spine = 0;
        let mut node = self.root;
        while let Some(n) = node {
            spine += 1;
            node = pool.nodes.right(n);
        }
        self.t.set(format!("size of {}", self.name), self.size);
        self.t.set(format!("right spine of {}", self.name), spine);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut pool = Pool { nodes: t.nodes("heap", "tree"), npl: Vec::new() };
    let two = input.contains("second");
    let mut heap = LeftistHeap::new(t, if two { "H1" } else { "H" }, "root");
    for key in input["first"].as_array() {
        heap.insert(&mut pool, key.as_i64());
    }
    let mut other = LeftistHeap::new(t, "H2", "H2");
    if two {
        for key in input["second"].as_array() {
            other.insert(&mut pool, key.as_i64());
        }
    }
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => heap.insert(&mut pool, operation[1].as_i64()),
            "extract_min" => {
                heap.extract_min(&mut pool);
            }
            "union" if two => heap.unite(&mut pool, &mut other),
            _ => {}
        }
    }
}
