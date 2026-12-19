//! Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
//! bound cannot beat the best packing found.

use algoviz::prelude::*;

/// Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order.
fn by_value_per_weight(weights: &[i64], values: &[i64]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..weights.len()).collect();
    for i in 1..order.len() {
        // values[a] / weights[a] > values[b] / weights[b], compared without division
        let mut k = i;
        while k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]] {
            order.swap(k, k - 1);
            k -= 1;
        }
    }
    order
}

/// Items already sorted by value per unit of weight, and the search over them.
struct Knapsack<'a> {
    items: &'a mut TracedGrid,
    nodes: &'a mut TracedNodes,
    t: &'a Tracer,
    labels: Vec<String>,
    weights: Vec<i64>,
    values: Vec<i64>,
    capacity: i64,
    taken: Vec<bool>,      // the choices on the way down to the node being explored
    best: i64,             // the incumbent: the most valuable packing found so far (the empty one to begin with)
    best_taken: Vec<bool>, // the choices on the way down to it
}

impl Knapsack<'_> {
    fn count(&self) -> usize {
        self.weights.len()
    }

    /// The fractional relaxation: fill the room left greedily and take a fraction of the first item that does not fit.
    /// No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
    fn bound(&self, level: usize, weight: i64, value: i64) -> i64 {
        let mut room = self.capacity - weight;
        let mut total = value;
        let mut k = level;
        while k < self.count() && self.weights[k] <= room {
            room -= self.weights[k];
            total += self.values[k];
            k += 1;
        }
        if k < self.count() {
            total += self.values[k] * room / self.weights[k];
        }
        total
    }

    /// Explore the node that has decided the first `level` items, holding this weight and value.
    fn search(&mut self, node: Node, level: usize, weight: i64, value: i64) {
        self.nodes.mark(node, "active");
        if value > self.best {
            // Every node is a packing that fits: the items taken so far.
            self.best = value;
            self.best_taken = self.taken.clone();
            self.t.set("best", self.best);
        }
        if level == self.count() {
            self.nodes.mark(node, "visited");
            return;
        }
        let limit = self.bound(level, weight, value);
        self.nodes.note(node, format!("≤{limit}"));
        if limit == value {
            // No item below fits in the room left, so this node's packing is the best its branch holds.
            self.t.note("Nothing more fits below this node: its packing is complete");
            self.nodes.mark(node, "visited");
            return;
        }
        if limit <= self.best {
            self.t.note(format!("Bound {limit} cannot beat the best packing, {}: prune", self.best));
            self.nodes.mark(node, "rejected");
            return;
        }

        self.items.mark(level, 0, "active");
        let label = self.labels[level].clone();
        if weight + self.weights[level] <= self.capacity {
            let taken = value + self.values[level];
            let take = self.nodes.create_labelled(taken, &format!("+{label} {taken}"));
            self.nodes.set_left(node, take);
            self.taken.push(true);
            self.search(take, level + 1, weight + self.weights[level], taken);
            self.taken.pop();
        } else {
            // Taking the item would break the weight limit: that branch does not exist.
            let heavy = self.nodes.create_labelled(value, &format!("+{label} over"));
            self.nodes.set_left(node, heavy);
            self.nodes.mark(heavy, "rejected");
        }
        let skip = self.nodes.create_labelled(value, &format!("-{label} {value}"));
        self.nodes.set_right(node, skip);
        self.taken.push(false);
        self.search(skip, level + 1, weight, value);
        self.taken.pop();
        self.items.mark(level, 0, "idle");
        self.nodes.mark(node, "visited");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let given = &input["items"];
    let capacity = input["capacity"].as_i64();
    let mut given_weights = Vec::new();
    let mut given_values = Vec::new();
    for item in given.as_array() {
        given_weights.push(item["weight"].as_i64());
        given_values.push(item["value"].as_i64());
    }
    let order = by_value_per_weight(&given_weights, &given_values);
    let mut labels = Vec::new();
    let mut weights = Vec::new();
    let mut values = Vec::new();
    for &k in &order {
        labels.push(given[k]["label"].as_str().to_string());
        weights.push(given_weights[k]);
        values.push(given_values[k]);
    }
    let mut items = t.table("items", &labels, &["weight", "value", "value per weight"]);
    for r in 0..order.len() {
        items.set(r, 0, weights[r]);
        items.set(r, 1, values[r]);
        items.set_real(r, 2, values[r] as f64 / weights[r] as f64);
    }
    t.set("capacity", capacity);
    t.legend("rejected", "Pruned");
    t.legend("path", "Best packing");
    let mut nodes = t.nodes("search tree", "tree");
    t.set("best", 0);
    let root = nodes.create_labelled(0, "start 0");
    let mut knapsack = Knapsack {
        items: &mut items,
        nodes: &mut nodes,
        t,
        labels,
        weights,
        values,
        capacity,
        taken: Vec::new(),
        best: 0,
        best_taken: Vec::new(),
    };
    knapsack.search(root, 0, 0, 0);
    let best = knapsack.best;
    let best_taken = knapsack.best_taken;

    // The answer: the path from the root down to the node that set the final incumbent.
    let mut node = root;
    nodes.mark(node, "path");
    for taken in best_taken {
        node = if taken { nodes.left(node) } else { nodes.right(node) }.unwrap();
        nodes.mark(node, "path");
    }
    t.note(format!("Best packing: value {best}"));
}
