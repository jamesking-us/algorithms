//! A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).

use algoviz::prelude::*;

/// One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
///
/// Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
/// The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
/// The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
/// Clusters and the summary are made the first time something goes into them.
struct Veb {
    u: i64,
    root_u: i64,
    node: Node, // the box
    summary: Option<Box<Veb>>,
    clusters: Vec<Option<Box<Veb>>>,
}

impl Veb {
    fn new(nodes: &mut TracedNodes, universe: i64) -> Veb {
        let node = nodes.create_keys(Vec::new());
        let mut root_u = 2;
        while root_u * root_u < universe {
            root_u *= root_u; // sqrt(u): u is 2 to the power of a power of two
        }
        nodes.note(node, format!("u={universe}"));
        let mut clusters = Vec::new();
        if universe > 2 {
            clusters.resize_with(root_u as usize, || None);
        }
        Veb { u: universe, root_u, node, summary: None, clusters }
    }

    fn empty(&self, nodes: &TracedNodes) -> bool {
        nodes.key_count(self.node) == 0
    }

    fn minimum(&self, nodes: &TracedNodes) -> i64 {
        nodes.key(self.node, 0)
    }

    fn maximum(&self, nodes: &TracedNodes) -> i64 {
        nodes.key(self.node, nodes.key_count(self.node) - 1)
    }

    fn set_min_max(&self, nodes: &mut TracedNodes, lo: i64, hi: i64) {
        nodes.set_keys(self.node, if lo == hi { vec![lo] } else { vec![lo, hi] });
    }

    fn high(&self, x: i64) -> i64 {
        x / self.root_u // which cluster x belongs to
    }

    fn low(&self, x: i64) -> i64 {
        x % self.root_u // where x is within its cluster
    }

    fn index(&self, high: i64, low: i64) -> i64 {
        high * self.root_u + low
    }
}

/// The tracer, the pool of boxes and the marks, apart from the structures, so that a structure
/// can be changed while they are used.
struct Context {
    t: Tracer,
    nodes: TracedNodes,
    marked: Vec<Node>, // boxes the last operation visited
}

struct VanEmdeBoasTree {
    context: Context,
    root: Veb,
}

impl VanEmdeBoasTree {
    fn new(t: &Tracer, universe: i64) -> VanEmdeBoasTree {
        let mut nodes = t.nodes("tree", "tree");
        let root = Veb::new(&mut nodes, universe);
        nodes.pointer("root", root.node);
        VanEmdeBoasTree { context: Context { t: t.clone(), nodes, marked: Vec::new() }, root }
    }

    fn insert(&mut self, x: i64) {
        self.context.clear_marks();
        self.context.t.note(format!("Insert {x}"));
        self.context.insert(&mut self.root, x);
    }

    /// The smallest value in the set that is larger than x, or nothing.
    fn successor(&mut self, x: i64) -> Option<i64> {
        self.context.clear_marks();
        self.context.t.note(format!("Successor of {x}"));
        let found = self.context.successor(&self.root, x);
        match found {
            Some(found) => self.context.t.set("successor", found),
            None => self.context.t.set("successor", "none"),
        }
        found
    }
}

impl Context {
    fn insert(&mut self, v: &mut Veb, mut x: i64) {
        self.visit(v);
        if v.empty(&self.nodes) {
            v.set_min_max(&mut self.nodes, x, x); // an empty structure takes x as its minimum and maximum, and nothing below changes
            return;
        }
        let lo = v.minimum(&self.nodes);
        let hi = v.maximum(&self.nodes);
        if x == lo || x == hi {
            return; // already in the set
        }
        if x < lo {
            self.t.note(format!("{x} is the new minimum here; the old minimum, {lo}, goes down instead"));
            v.set_min_max(&mut self.nodes, x, hi);
            x = lo;
        }
        if v.u > 2 {
            let h = v.high(x);
            self.cluster_of(v, h);
            if v.clusters[h as usize].as_ref().unwrap().empty(&self.nodes) {
                // The only recursive call that does real work: the cluster's own insert is O(1).
                self.t.note(format!(
                    "{x} goes to cluster {h} as {}. The cluster is empty: record {h} in the summary",
                    v.low(x)
                ));
                self.summary_of(v);
                self.insert(v.summary.as_mut().unwrap(), h);
                let low = v.low(x);
                let cluster = v.clusters[h as usize].as_ref().unwrap();
                self.visit(cluster);
                cluster.set_min_max(&mut self.nodes, low, low);
            } else {
                self.t.note(format!("{x} goes to cluster {h} as {}", v.low(x)));
                let low = v.low(x);
                self.insert(v.clusters[h as usize].as_mut().unwrap(), low);
            }
        }
        if x > hi {
            let lowest = v.minimum(&self.nodes);
            v.set_min_max(&mut self.nodes, lowest, x);
        }
    }

    /// Cluster h of v, made now if it has never been used.
    fn cluster_of(&mut self, v: &mut Veb, h: i64) {
        if v.clusters[h as usize].is_none() {
            let cluster = Veb::new(&mut self.nodes, v.root_u);
            self.nodes.set_child(v.node, &format!("c{h}"), cluster.node);
            v.clusters[h as usize] = Some(Box::new(cluster));
        }
    }

    fn summary_of(&mut self, v: &mut Veb) {
        if v.summary.is_none() {
            let summary = Veb::new(&mut self.nodes, v.root_u);
            self.nodes.set_child(v.node, "summary", summary.node);
            v.summary = Some(Box::new(summary));
        }
    }

    fn successor(&mut self, v: &Veb, x: i64) -> Option<i64> {
        self.visit(v);
        if v.empty(&self.nodes) {
            return None;
        }
        if v.u == 2 {
            if x == 0 && v.maximum(&self.nodes) == 1 {
                return Some(1);
            }
            return None;
        }
        let lo = v.minimum(&self.nodes);
        if x < lo {
            self.t.note(format!("{x} is below the minimum here: the answer is the minimum, {lo}"));
            return Some(lo);
        }
        let h = v.high(x);
        let l = v.low(x);
        if let Some(cluster) = v.clusters[h as usize].as_deref()
            && !cluster.empty(&self.nodes)
        {
            self.visit(cluster);
            if l < cluster.maximum(&self.nodes) {
                // The answer is in x's own cluster: one recursive call, and the summary is not needed.
                self.t.note(format!("{x} is {l} in cluster {h}, below the cluster's maximum: look inside the cluster"));
                let offset = self.successor(cluster, l);
                return Some(v.index(h, offset.unwrap()));
            }
        }
        // Otherwise it is the minimum of the next cluster in use, which the summary knows.
        self.t.note(format!("Nothing after {x} in cluster {h}: ask the summary for the next cluster in use"));
        let summary = v.summary.as_deref()?;
        let next_cluster = self.successor(summary, h)?;
        let next = v.clusters[next_cluster as usize].as_deref().unwrap();
        self.visit(next);
        self.t.note(format!("The answer is the minimum of cluster {next_cluster}"));
        let offset = next.minimum(&self.nodes);
        Some(v.index(next_cluster, offset))
    }

    fn visit(&mut self, v: &Veb) {
        if !self.marked.contains(&v.node) {
            self.nodes.mark(v.node, "active");
            self.marked.push(v.node);
        }
    }

    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

fn apply(tree: &mut VanEmdeBoasTree, operation: &Json) {
    match operation[0].as_str() {
        "insert" => tree.insert(operation[1].as_i64()),
        "successor" => {
            tree.successor(operation[1].as_i64());
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = VanEmdeBoasTree::new(t, input["universe"].as_i64());
    for operation in input["operations"].as_array() {
        apply(&mut tree, operation);
    }
}
