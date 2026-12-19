//! Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.

use algoviz::prelude::*;

const AXES: [&str; 2] = ["x", "y"];

/// What one node of a tree does: the test `axis < threshold`, or in a leaf (no axis) only a prediction.
#[derive(Clone, Copy)]
struct Rule {
    axis: Option<usize>,
    threshold: f64,
    prediction: usize,
}

/// The part of the plane that reaches a node.
struct Bounds {
    x_low: f64,
    x_high: f64,
    y_low: f64,
    y_high: f64,
}

type Line = Vec<(f64, f64)>;

fn sum(counts: &[i64]) -> i64 {
    counts.iter().sum()
}

/// Gini impurity: the chance that two points drawn at random from the node are of different classes.
fn gini(counts: &[i64]) -> f64 {
    let total = sum(counts);
    let mut impurity = 1.0;
    for &count in counts {
        let share = count as f64 / total as f64;
        impurity -= share * share;
    }
    impurity
}

/// The class with the most votes or points; the earliest of several equally common.
fn majority(counts: &[i64]) -> usize {
    let mut best = 0;
    for c in 0..counts.len() {
        if counts[c] > counts[best] {
            best = c;
        }
    }
    best
}

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

/// The two ends of the line `axis = threshold` where it crosses the box.
fn boundary(axis: usize, threshold: f64, bounds: &Bounds) -> Line {
    if axis == 0 {
        return vec![(threshold, bounds.y_low), (threshold, bounds.y_high)];
    }
    vec![(bounds.x_low, threshold), (bounds.x_high, threshold)]
}

fn outline(bounds: &Bounds) -> Line {
    vec![
        (bounds.x_low, bounds.y_low),
        (bounds.x_high, bounds.y_low),
        (bounds.x_high, bounds.y_high),
        (bounds.x_low, bounds.y_high),
    ]
}

/// Walk one tree from its root to a leaf, going left whenever the node's test passes. A `name` shows the walk.
fn predict_tree(nodes: &TracedNodes, rules: &[Rule], root: Node, x: f64, y: f64, name: &str) -> usize {
    let mut node = root;
    loop {
        if !name.is_empty() {
            nodes.pointer(name, node);
        }
        let rule = rules[node.id()];
        let Some(axis) = rule.axis else {
            return rule.prediction;
        };
        let value = if axis == 0 { x } else { y };
        node = if value < rule.threshold { nodes.left(node) } else { nodes.right(node) }.unwrap();
    }
}

/// Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split.
struct Forest<'a> {
    plane: &'a TracedPlane,
    nodes: &'a mut TracedNodes,
    t: &'a Tracer,
    points: Vec<usize>,
    labels: Vec<usize>,
    classes: usize,
    max_depth: i64,
    prng: &'a mut Prng,
    rules: Vec<Rule>, // indexed by node id
    roots: Vec<Node>,
    lines: Vec<String>, // the split lines of the tree being grown
}

impl<'a> Forest<'a> {
    #[allow(clippy::too_many_arguments)]
    fn new(
        plane: &'a TracedPlane,
        nodes: &'a mut TracedNodes,
        t: &'a Tracer,
        points: Vec<usize>,
        labels: Vec<usize>,
        max_depth: i64,
        prng: &'a mut Prng,
    ) -> Forest<'a> {
        let classes = labels.iter().max().unwrap() + 1;
        Forest {
            plane,
            nodes,
            t,
            points,
            labels,
            classes,
            max_depth,
            prng,
            rules: Vec::new(),
            roots: Vec::new(),
            lines: Vec::new(),
        }
    }

    /// The node that gathers the trees' votes is not a test.
    fn add_vote_node(&mut self) {
        self.rules.push(Rule { axis: None, threshold: 0.0, prediction: 0 });
    }

    /// Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn.
    fn plant(&mut self, vote: Node, whole: &Bounds) -> Vec<bool> {
        let n = self.points.len();
        let mut sample = Vec::new();
        for _ in 0..n {
            sample.push(self.prng.next_int(n));
        }
        let mut drawn = vec![false; n];
        for &i in &sample {
            drawn[i] = true;
        }
        // Points never drawn are "out of bag": this tree does not see them.
        let out: Vec<usize> = (0..n).filter(|&i| !drawn[i]).map(|i| self.points[i]).collect();
        self.plane.mark_all(&self.points, "idle");
        self.plane.mark_all(&out, "rejected");
        self.t.set("out of bag", out.len());
        self.lines.clear();
        let side = format!("tree {}", self.roots.len() + 1);
        let root = self.grow(&sample, whole, 0, vote, &side);
        self.roots.push(root);
        self.plane.path("region", &[], false, None);
        for name in &self.lines {
            self.plane.path(name, &[], false, None);
        }
        drawn
    }

    /// The fraction of the trees so far that vote for class 2 at (x, y).
    fn share(&self, x: f64, y: f64) -> f64 {
        let mut votes = 0;
        for &root in &self.roots {
            if predict_tree(self.nodes, &self.rules, root, x, y, "") == 1 {
                votes += 1;
            }
        }
        votes as f64 / self.roots.len() as f64
    }

    fn coordinate(&self, i: usize, axis: usize) -> f64 {
        if axis == 0 { self.plane.x(self.points[i]) } else { self.plane.y(self.points[i]) }
    }

    /// How many of the points belong to each class, counting a point drawn twice twice.
    fn count(&self, members: &[usize]) -> Vec<i64> {
        let mut counts = vec![0; self.classes];
        for &i in members {
            counts[self.labels[i]] += 1;
        }
        counts
    }

    /// The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
    /// Of equally good thresholds the lowest wins. Nothing if every point has the same value on this axis.
    fn best_threshold(&self, members: &[usize], axis: usize) -> Option<f64> {
        let mut values: Vec<f64> = members.iter().map(|&i| self.coordinate(i, axis)).collect();
        values.sort_by(|a, b| a.partial_cmp(b).unwrap());
        values.dedup();
        let mut best: Option<f64> = None;
        let mut best_impurity = 0.0;
        for k in 0..values.len().saturating_sub(1) {
            let threshold = (values[k] + values[k + 1]) / 2.0;
            let mut below = Vec::new();
            let mut above = Vec::new();
            for &i in members {
                if self.coordinate(i, axis) < threshold {
                    below.push(i);
                } else {
                    above.push(i);
                }
            }
            let low = self.count(&below);
            let high = self.count(&above);
            let impurity = (sum(&low) as f64 * gini(&low) + sum(&high) as f64 * gini(&high)) / members.len() as f64;
            if best.is_none() || impurity < best_impurity {
                best = Some(threshold);
                best_impurity = impurity;
            }
        }
        best
    }

    fn leaf(&mut self, members: &[usize], counts: &[i64], prediction: usize) -> Node {
        let size = members.len();
        let node = self.nodes.create_labelled(size, &(prediction + 1).to_string());
        self.nodes.note(node, format!("{} of {}", counts[prediction], size));
        self.nodes.mark(node, "done");
        self.rules.push(Rule { axis: None, threshold: 0.0, prediction });
        node
    }

    /// Build the subtree for the sample `members`, which all lie in `bounds`, and hang it under `parent`.
    fn grow(&mut self, members: &[usize], bounds: &Bounds, depth: i64, parent: Node, side: &str) -> Node {
        let size = members.len();
        self.t.enter("grow", &[("depth", depth.into()), ("points", size.into())]);
        self.plane.path("region", &outline(bounds), true, "active");
        let counts = self.count(members);
        let prediction = majority(&counts);
        let mut axis = 0;
        let mut threshold = None;
        if (counts[prediction] as usize) < size && depth < self.max_depth {
            // The random part of a random forest: this split may only look at one feature, drawn at random.
            axis = self.prng.next_int(2usize);
            self.t.set("feature", AXES[axis]);
            threshold = self.best_threshold(members, axis);
        }
        let Some(threshold) = threshold else {
            let node = self.leaf(members, &counts, prediction);
            self.nodes.set_child(parent, side, node);
            self.t.exit();
            return node;
        };

        let test = format!("{} < {}", AXES[axis], decimal(threshold));
        let node = self.nodes.create_labelled(size, &test);
        self.rules.push(Rule { axis: Some(axis), threshold, prediction });
        self.nodes.set_child(parent, side, node);
        let name = format!("tree {}: {}", self.roots.len() + 1, test);
        self.plane.path(&name, &boundary(axis, threshold, bounds), false, None);
        self.lines.push(name);

        let mut below = Vec::new();
        let mut above = Vec::new();
        for &i in members {
            if self.coordinate(i, axis) < threshold {
                below.push(i);
            } else {
                above.push(i);
            }
        }
        if axis == 0 {
            let left = Bounds { x_low: bounds.x_low, x_high: threshold, y_low: bounds.y_low, y_high: bounds.y_high };
            self.grow(&below, &left, depth + 1, node, "left");
            let right = Bounds { x_low: threshold, x_high: bounds.x_high, y_low: bounds.y_low, y_high: bounds.y_high };
            self.grow(&above, &right, depth + 1, node, "right");
        } else {
            let left = Bounds { x_low: bounds.x_low, x_high: bounds.x_high, y_low: bounds.y_low, y_high: threshold };
            self.grow(&below, &left, depth + 1, node, "left");
            let right = Bounds { x_low: bounds.x_low, x_high: bounds.x_high, y_low: threshold, y_high: bounds.y_high };
            self.grow(&above, &right, depth + 1, node, "right");
        }
        self.t.exit();
        node
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut labels = Vec::new();
    for item in input["points"].as_array() {
        let label = item[2].as_usize();
        let point = plane.add(item[0].as_f64(), item[1].as_f64());
        plane.group(point, label);
        points.push(point);
        labels.push(label);
    }
    let trees = input["trees"].as_usize();
    let mut nodes = t.nodes("forest", "tree");
    let queries = input["queries"].as_array();
    let rows: Vec<String> = (0..queries.len()).map(|q| format!("query {}", q + 1)).collect();
    let mut columns: Vec<String> = (0..trees).map(|k| format!("tree {}", k + 1)).collect();
    columns.push("forest".to_string());
    let mut votes = t.table("votes", &rows, &columns);
    let max_depth = input["max_depth"].as_i64();
    t.set("depth limit", max_depth);

    let mut prng = Prng::new(input["seed"].as_u64());
    let vote = nodes.create_labelled(trees, "vote");
    let whole = Bounds { x_low: plane.x_min(), x_high: plane.x_max(), y_low: plane.y_min(), y_high: plane.y_max() };
    let mut forest = Forest::new(&plane, &mut nodes, t, points.clone(), labels.clone(), max_depth, &mut prng);
    forest.add_vote_node();
    let mut in_bag = Vec::new();
    for k in 0..trees {
        t.set("tree", k + 1);
        in_bag.push(forest.plant(vote, &whole));
        plane.set_field(21, 21, |x, y| forest.share(x, y), false);
    }
    plane.mark_all(&points, "idle");
    t.set("feature", Json::Null);
    let classes = forest.classes;
    let Forest { rules, roots, .. } = forest;

    // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
    let mut wrong = 0;
    let mut judged = 0;
    for i in 0..points.len() {
        let mut ballot = vec![0; classes];
        for k in 0..trees {
            if !in_bag[k][i] {
                ballot[predict_tree(&nodes, &rules, roots[k], plane.x(points[i]), plane.y(points[i]), "")] += 1;
            }
        }
        if sum(&ballot) > 0 {
            judged += 1;
            if majority(&ballot) != labels[i] {
                wrong += 1;
            }
        }
    }
    t.set("out of bag", Json::Null);
    t.set("out-of-bag errors", format!("{wrong} of {judged}"));

    for (q, at) in queries.iter().enumerate() {
        let x = at[0].as_f64();
        let y = at[1].as_f64();
        let label = format!("query {}", q + 1);
        let query = plane.add_with(x, y, label.as_str(), "diamond");
        let mut ballot = vec![0; classes];
        for k in 0..trees {
            let choice = predict_tree(&nodes, &rules, roots[k], x, y, "query");
            votes.set(q, k, choice + 1);
            ballot[choice] += 1;
        }
        let winner = majority(&ballot);
        votes.set(q, trees, winner + 1);
        votes.mark(q, trees, "done");
        plane.group(query, winner);
    }
    if !queries.is_empty() {
        nodes.drop("query");
    }
}
