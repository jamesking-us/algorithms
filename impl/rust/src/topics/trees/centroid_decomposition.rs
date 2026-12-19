//! Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.

use algoviz::prelude::*;

/// Builds the centroid tree of a tree.
///
/// A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
/// total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
/// centroid tree: its root is the first centroid and the children of a centroid are the
/// centroids of the pieces it left. Every piece is at most half the size of the one before,
/// so the centroid tree is at most log2(n) + 1 levels deep.
struct CentroidDecomposition {
    t: Tracer,
    tree: TracedGraph,
    removed: Vec<bool>,
    size: Vec<i64>,
    centroids: TracedNodes,
    order: Vec<usize>, // the centroids in the order they are found
}

impl CentroidDecomposition {
    fn new(t: &Tracer, tree: TracedGraph) -> CentroidDecomposition {
        let n = tree.size();
        let centroids = t.nodes("centroid tree", "tree");
        t.legend("done", "Removed centroid");
        t.legend("rejected", "Cut");
        CentroidDecomposition {
            t: t.clone(),
            tree,
            removed: vec![false; n],
            size: vec![0; n],
            centroids,
            order: Vec::new(),
        }
    }

    /// The centroid tree of the piece that contains `entry`.
    fn decompose(&mut self, entry: usize) -> Node {
        self.decompose_piece(entry, None, "")
    }

    fn decompose_piece(&mut self, entry: usize, above: Option<Node>, field: &str) -> Node {
        let total = self.sizes(entry, None);
        if total > 1 {
            self.t.note(format!(
                "A piece of {total} nodes: from {}, step towards any part of more than {}",
                self.tree.label(entry),
                total / 2
            ));
        }
        let centroid = self.find(entry, total);
        self.removed[centroid] = true;
        self.order.push(centroid);
        self.tree.mark_node(centroid, "done");
        let label = self.tree.label(centroid).to_string();
        let node = self.centroids.create_labelled(centroid, &label);
        if let Some(above) = above {
            self.centroids.set_child(above, field, node);
        }
        let mut pieces = Vec::new();
        for v in self.tree.neighbors(centroid) {
            if !self.removed[v] {
                pieces.push(v);
            }
        }
        for &v in &pieces {
            self.tree.mark_edge(centroid, v, "rejected"); // removing the centroid cuts its edges
        }
        if !pieces.is_empty() {
            let count = pieces.len();
            self.t.note(format!(
                "Remove {label}: {count}{} left, none bigger than {}",
                if count > 1 { " pieces" } else { " piece" },
                total / 2
            ));
        }
        for (k, &v) in pieces.iter().enumerate() {
            self.decompose_piece(v, Some(node), &k.to_string());
        }
        node
    }

    /// The size of u's subtree within its piece, with the piece hung from the node the search began at.
    fn sizes(&mut self, u: usize, parent: Option<usize>) -> i64 {
        self.size[u] = 1;
        for v in self.tree.neighbors(u) {
            if Some(v) != parent && !self.removed[v] {
                self.size[u] += self.sizes(v, Some(u));
            }
        }
        self.tree.set_value(u, self.size[u]);
        self.size[u]
    }

    /// Walk from the entry towards a part of more than total / 2 nodes until there is none.
    fn find(&mut self, entry: usize, total: i64) -> usize {
        let mut u = entry;
        let mut came_from: Option<usize> = None;
        let mut walked = vec![u];
        self.tree.mark_node(u, "active");
        loop {
            let mut heavier: Option<usize> = None;
            for v in self.tree.neighbors(u) {
                if heavier.is_none() && Some(v) != came_from && !self.removed[v] && 2 * self.size[v] > total {
                    heavier = Some(v);
                }
            }
            // every part below u is at most half, and so is the part above: total - size[u] < total / 2
            let Some(next) = heavier else {
                break;
            };
            came_from = Some(u);
            u = next;
            walked.push(u);
            self.tree.mark_node(u, "active");
        }
        for &node in &walked[..walked.len() - 1] {
            self.tree.mark_node(node, "idle");
        }
        u
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let tree = t.graph("tree", &input["tree"]);
    let mut decomposition = CentroidDecomposition::new(t, tree);
    decomposition.decompose(input["start"].as_usize());
}
