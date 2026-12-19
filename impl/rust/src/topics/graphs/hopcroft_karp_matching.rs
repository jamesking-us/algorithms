//! Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.

use algoviz::prelude::*;

/// A bipartite graph whose first `left` nodes are the left side, and a matching in it.
/// Every edge joins a left node to a right node. The matching starts empty.
struct Matching<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    left: usize,
    adj: Vec<Vec<usize>>, // the right nodes beside each left node
    mate: Vec<Option<usize>>,
    layer: Vec<i64>, // the node's layer in this phase, or -1 if it has none or is used up
    size: i64,
}

impl<'a> Matching<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, left: usize) -> Matching<'a> {
        let mut adj: Vec<Vec<usize>> = vec![Vec::new(); left];
        for edge in g.edges() {
            adj[edge.u.min(edge.v)].push(edge.u.max(edge.v));
        }
        Matching { g, t, left, adj, mate: vec![None; g.size()], layer: vec![-1; g.size()], size: 0 }
    }

    /// The node each node is matched with, or None if it is free.
    fn mate(&self) -> &[Option<usize>] {
        &self.mate
    }

    /// Run phases until no augmenting path is left. Returns the number of phases.
    fn grow(&mut self) -> i64 {
        let mut phases = 0;
        self.t.set("matched", 0);
        while self.find_layers() {
            phases += 1;
            self.t.set("phase", phases);
            for u in 0..self.left {
                if self.mate[u].is_none() && self.augment(u) {
                    self.g.mark_node(u, "done");
                    self.size += 1;
                    self.t.set("matched", self.size);
                }
            }
        }
        phases
    }

    /// Say why the matching cannot grow. Returns the left nodes the last search reached.
    /// If some left node is free, those nodes have fewer neighbours than there are of them.
    fn explain(&self) -> Vec<usize> {
        let mut crowd = Vec::new();
        for u in 0..self.left {
            if self.layer[u] != -1 {
                crowd.push(u);
            }
        }
        if crowd.is_empty() {
            if 2 * self.left == self.g.size() {
                self.t.note("Every node is matched: the matching is perfect");
            } else {
                self.t.note("Every left node is matched, so no larger matching exists");
            }
            return crowd;
        }
        let mut beside = Vec::new();
        for v in self.left..self.g.size() {
            if self.layer[v] != -1 {
                beside.push(v);
            }
        }
        for &u in &crowd {
            self.g.mark_node(u, "target");
        }
        self.t.note(format!(
            "No free right node can be reached, so no larger matching exists. On the left, {} can be matched only with {}: {} into {} does not go",
            self.names(&crowd),
            self.names(&beside),
            crowd.len(),
            beside.len()
        ));
        crowd
    }

    /// Breadth-first search from every free left node at once.
    ///
    /// It goes right along edges outside the matching and comes back left along edges in it,
    /// one layer at a time, and stops at the first layer that holds a free right node.
    /// Returns whether there is one: if so, the layers contain every shortest augmenting path.
    fn find_layers(&mut self) -> bool {
        let g = self.g;
        let n = g.size();
        let mut shown = vec![false; n];
        for x in 0..n {
            shown[x] = self.layer[x] != -1;
        }
        self.layer = vec![-1; n];
        let mut frontier = Vec::new();
        for u in 0..self.left {
            if self.mate[u].is_none() {
                self.layer[u] = 0;
                g.set_value(u, 0);
                frontier.push(u);
            }
        }

        let mut found = false;
        let mut depth = 0;
        while !frontier.is_empty() && !found {
            let mut reached = Vec::new(); // the matched right nodes of the next layer
            for &u in &frontier {
                for &v in &self.adj[u] {
                    if self.layer[v] == -1 {
                        g.inspect(u, v);
                        self.layer[v] = depth + 1;
                        g.set_value(v, depth + 1);
                        if self.mate[v].is_none() {
                            found = true;
                        } else {
                            reached.push(v);
                        }
                    }
                }
            }
            frontier.clear();
            if !found {
                for v in reached {
                    let u = self.mate[v].unwrap(); // the only way on from a matched right node is back along its matched edge
                    g.inspect(v, u);
                    self.layer[u] = depth + 2;
                    g.set_value(u, depth + 2);
                    frontier.push(u);
                }
            }
            depth += 2;
        }

        for x in 0..n {
            if shown[x] && self.layer[x] == -1 {
                g.clear_value(x);
            }
        }
        found
    }

    /// Take x out of the layers: no other path of this phase may pass through it.
    fn use_up(&mut self, x: usize) {
        self.layer[x] = -1;
        self.g.clear_value(x);
    }

    /// Depth-first search from left node u for a free right node, gaining one layer at every step.
    ///
    /// On the way back, every edge of the path changes sides: u takes the right node it
    /// stepped to, and that node's old partner has already taken another.
    fn augment(&mut self, u: usize) -> bool {
        let g = self.g;
        self.t.enter("augment", &[("node", g.label(u).into())]);
        let neighbours = self.adj[u].clone();
        for v in neighbours {
            if self.layer[v] == self.layer[u] + 1 {
                g.mark_edge(u, v, "tree");
                let partner = self.mate[v];
                if partner.is_none() {
                    g.mark_node(v, "done"); // a free right node: the path ends here
                }
                // A matched right node leads on only along its matched edge, and only to the next layer.
                let extends = match partner {
                    None => true,
                    Some(p) => self.layer[p] == self.layer[v] + 1 && self.augment(p),
                };
                if extends {
                    if let Some(p) = partner {
                        g.mark_edge(p, v, "idle"); // no longer in the matching
                    }
                    self.mate[u] = Some(v);
                    self.mate[v] = Some(u);
                    g.mark_edge(u, v, "path");
                    self.use_up(v);
                    self.use_up(u);
                    self.t.exit();
                    return true;
                }
                g.mark_edge(u, v, "idle");
                self.use_up(v); // nothing beyond v: no later search needs to try it
            }
        }
        self.use_up(u);
        self.t.exit();
        false
    }

    /// The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none.
    fn names(&self, nodes: &[usize]) -> String {
        if nodes.is_empty() {
            return "nothing".to_string();
        }
        let mut text = self.g.label(nodes[0]).to_string();
        for k in 1..nodes.len() {
            text += if k + 1 == nodes.len() { " and " } else { ", " };
            text += self.g.label(nodes[k]);
        }
        text
    }
}

#[allow(dead_code)]
struct Result {
    mate: Vec<Option<usize>>, // each node's partner, or None if it has none
    phases: i64,              // how many phases it took
    crowd: Vec<usize>,        // the left set that shows the matching is maximum
}

fn maximum_matching(g: &TracedGraph, t: &Tracer, left: usize) -> Result {
    let mut matching = Matching::new(g, t, left);
    let phases = matching.grow();
    let crowd = matching.explain();
    Result { mate: matching.mate().to_vec(), phases, crowd }
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    maximum_matching(&g, t, input["left"].as_usize());
}
