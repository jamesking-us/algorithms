//! A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.

use algoviz::prelude::*;

/// The number written in base 2.
fn binary(mut n: i64) -> String {
    let mut digits = String::new();
    while n > 0 {
        digits = format!("{}{digits}", n % 2);
        n /= 2;
    }
    if digits.is_empty() { "0".to_string() } else { digits }
}

/// A min-heap of integers as a forest of binomial trees, at most one of each degree.
///
/// The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
/// child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
/// values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is
/// never larger than its children. The roots hang under the heap's head, in increasing degree,
/// and each is labelled with its tree's name.
///
/// Both heaps of a union draw into one pool of nodes, which every method is handed.
struct BinomialHeap {
    t: Tracer,
    label: String,
    head: Node,
    roots: Vec<Node>,
    size: i64,
}

impl BinomialHeap {
    fn new(t: &Tracer, nodes: &mut TracedNodes, label: &str) -> BinomialHeap {
        let head = nodes.create_labelled(0, label);
        BinomialHeap { t: t.clone(), label: label.to_string(), head, roots: Vec::new(), size: 0 }
    }

    fn show_size(&self) {
        self.t.set(format!("size of {}", self.label), self.size);
        self.t.set("in binary", binary(self.size));
    }

    /// A new value is a heap of one node, B0: add it as binary numbers are added, carrying.
    fn insert(&mut self, nodes: &mut TracedNodes, key: i64) {
        let node = nodes.create(key);
        nodes.note(node, "B0");
        self.unite(nodes, &[node], None);
        self.size += 1;
        self.show_size();
    }

    /// The root with the smallest key: the minimum is always a root.
    fn minimum(&self, nodes: &TracedNodes) -> Option<Node> {
        let mut best: Option<Node> = None;
        let mut best_key = 0;
        for &root in &self.roots {
            let key = nodes.value(root);
            if best.is_none() || key < best_key {
                best = Some(root);
                best_key = key;
                nodes.pointer("min", root);
            }
        }
        best
    }

    /// Remove the smallest root. Its children, youngest first, form a heap of their own: add it back.
    fn extract_min(&mut self, nodes: &mut TracedNodes) -> bool {
        if self.roots.is_empty() {
            self.t.note("The heap is empty: nothing to extract");
            return false;
        }
        let best = self.minimum(nodes).unwrap();
        let key = nodes.peek(best);
        self.t.set("extracted", key);
        self.roots.retain(|&root| root != best);
        nodes.set_children(self.head, self.roots.clone());
        // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
        let mut children = nodes.children(best).to_vec();
        children.reverse();
        let rest = nodes.create_labelled(0, "H'");
        nodes.set_children(best, Vec::new());
        nodes.set_children(rest, children.clone());
        for (k, &child) in children.iter().enumerate() {
            nodes.note(child, format!("B{k}"));
        }
        nodes.free(best);
        self.size -= 1;
        self.unite(nodes, &children, Some(rest));
        self.show_size();
        true
    }

    /// Take in the trees of another heap: merge the two root lists by degree, then link equal pairs.
    fn unite(&mut self, nodes: &mut TracedNodes, others: &[Node], other_head: Option<Node>) {
        let mut merged = Vec::new();
        let mut i = 0;
        let mut j = 0;
        while i < self.roots.len() || j < others.len() {
            if j == others.len()
                || (i < self.roots.len() && nodes.child_count(self.roots[i]) <= nodes.child_count(others[j]))
            {
                merged.push(self.roots[i]);
                i += 1;
            } else {
                merged.push(others[j]);
                j += 1;
            }
        }
        self.roots = merged;
        nodes.set_children(self.head, self.roots.clone());
        if let Some(other_head) = other_head {
            nodes.free(other_head);
        }

        // Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
        // and wherever two neighbours have the same degree, link them into one tree of the next
        // degree: that tree is the carry.
        i = 0;
        while i + 1 < self.roots.len() {
            let x = self.roots[i];
            let after = self.roots[i + 1];
            nodes.pointer("x", x);
            let degree = nodes.child_count(x);
            if degree != nodes.child_count(after) {
                i += 1; // a single tree of this degree: the bit is 1, no carry
            } else if i + 2 < self.roots.len() && nodes.child_count(self.roots[i + 2]) == degree {
                i += 1; // three of this degree: keep the first, link the other two
            } else {
                let x_key = nodes.value(x);
                let after_key = nodes.value(after);
                if x_key <= after_key {
                    self.link(nodes, after, x);
                    self.roots.remove(i + 1);
                } else {
                    self.link(nodes, x, after);
                    self.roots.remove(i);
                }
                nodes.set_children(self.head, self.roots.clone());
            }
        }
        nodes.drop("x");
    }

    /// Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other.
    fn link(&self, nodes: &mut TracedNodes, child: Node, root: Node) {
        let degree = nodes.child_count(root);
        self.t.note(format!("Two B{degree} trees: link them into one B{}, with the smaller key on top", degree + 1));
        let mut children = vec![child];
        children.extend_from_slice(nodes.children(root));
        nodes.set_children(root, children);
        nodes.note(child, "");
        nodes.note(root, format!("B{}", nodes.child_count(root)));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut nodes = t.nodes("heap", "tree");
    let two = input.contains("second");
    let mut heap = BinomialHeap::new(t, &mut nodes, if two { "H1" } else { "H" });
    for key in input["first"].as_array() {
        heap.insert(&mut nodes, key.as_i64());
    }
    let mut other: Option<BinomialHeap> = None;
    if two {
        let mut second = BinomialHeap::new(t, &mut nodes, "H2");
        for key in input["second"].as_array() {
            second.insert(&mut nodes, key.as_i64());
        }
        other = Some(second);
    }
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => heap.insert(&mut nodes, operation[1].as_i64()),
            "extract_min" => {
                heap.extract_min(&mut nodes);
            }
            "union" => {
                if let Some(other) = &other {
                    t.note(format!(
                        "Union: {} values join {}, as {} + {} in binary",
                        other.size,
                        heap.size,
                        binary(other.size),
                        binary(heap.size)
                    ));
                    heap.unite(&mut nodes, &other.roots, Some(other.head));
                    heap.size += other.size;
                    heap.show_size();
                }
            }
            _ => {}
        }
    }
}
