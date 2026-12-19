//! Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.

use algoviz::prelude::*;

fn labels(keys: &[i64]) -> Vec<String> {
    keys.iter().map(|key| key.to_string()).collect()
}

/// The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
///
/// The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
/// counting the root as depth 1, costs d comparisons each time it is looked up.
struct OptimalSearchTree {
    keys: Vec<i64>,
    frequencies: Vec<i64>,
    t: Tracer,
    cost: TracedGrid,
    roots: TracedGrid,
    root: Vec<Vec<usize>>,
    tree: TracedNodes,
}

impl OptimalSearchTree {
    fn new(keys: Vec<i64>, frequencies: Vec<i64>, t: &Tracer) -> Self {
        let cost = t.table("cost", &labels(&keys), &labels(&keys)); // cost[i][j]: the best tree for keys i..j
        let roots = t.table("root", &labels(&keys), &labels(&keys)); // the key at the root of that tree
        let root = vec![vec![0; keys.len()]; keys.len()]; // the same root, as a position among the keys
        let tree = t.nodes("tree", "tree");
        OptimalSearchTree {
            keys,
            frequencies,
            t: t.clone(),
            cost,
            roots,
            root,
            tree,
        }
    }

    /// Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys.
    fn fill(&mut self) -> i64 {
        let n = self.keys.len();
        if n == 0 {
            return 0;
        }
        let mut before = vec![0; n + 1]; // before[k]: the frequencies of the first k keys added up
        for k in 0..n {
            before[k + 1] = before[k] + self.frequencies[k];
            self.cost.set(k, k, self.frequencies[k]); // one key: it is the root, one comparison per search
            self.roots.set(k, k, self.keys[k]);
            self.root[k][k] = k;
        }

        for length in 2..=n {
            self.t.set("range length", length);
            let mut i = 0;
            while i + length <= n {
                let j = i + length - 1;
                let mut best = -1;
                for r in i..=j {
                    // try each key of the range as the root
                    let left = if r > i { self.cost.get(i, r - 1) } else { 0 };
                    let right = if r < j { self.cost.get(r + 1, j) } else { 0 };
                    if best == -1 || left + right < best {
                        // on a tie the smaller key stays
                        best = left + right;
                        self.root[i][j] = r;
                    }
                }
                // Under a root, every key of the range is one level deeper: one more comparison per search.
                self.cost.set(i, j, best + before[j + 1] - before[i]);
                self.roots.set(i, j, self.keys[self.root[i][j]]);
                i += 1;
            }
        }
        self.t.set("comparisons", self.cost.value(0, n - 1));
        self.cost.value(0, n - 1)
    }

    /// Hang the best tree for keys i..j under `parent`: its root first, then the two sides of the root.
    fn grow(&mut self, i: i64, j: i64, parent: Option<Node>) {
        if i > j {
            return;
        }
        let r = self.root[i as usize][j as usize];
        self.roots.mark(i, j, "path");
        let node = self.tree.create(self.keys[r]);
        self.tree.note(node, format!("×{}", self.frequencies[r]));
        match parent {
            None => self.tree.pointer("root", node),
            Some(parent) if self.keys[r] < self.tree.peek(parent) => self.tree.set_left(parent, node),
            Some(parent) => self.tree.set_right(parent, node),
        }
        self.grow(i, r as i64 - 1, Some(node));
        self.grow(r as i64 + 1, j, Some(node));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut best = OptimalSearchTree::new(input["keys"].as_i64_vec(), input["frequencies"].as_i64_vec(), t);
    best.fill();
    best.grow(0, input["keys"].len() as i64 - 1, None);
}
