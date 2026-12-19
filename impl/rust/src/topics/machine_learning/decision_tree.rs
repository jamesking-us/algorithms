//! Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.

use algoviz::prelude::*;

const AXES: [&str; 2] = ["x", "y"];

/// What one node of the tree does: the test `axis < threshold`, or in a leaf (no axis) only a prediction.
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

/// The class with the most points; the earliest of several equally common.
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

/// Walk from the root to a leaf, going left whenever the node's test passes. A `name` shows the walk.
fn predict(tree: &TracedNodes, rules: &[Rule], root: Node, x: f64, y: f64, name: &str) -> usize {
    let mut node = root;
    loop {
        if !name.is_empty() {
            tree.pointer(name, node);
        }
        let rule = rules[node.id()];
        let Some(axis) = rule.axis else {
            return rule.prediction;
        };
        let value = if axis == 0 { x } else { y };
        node = if value < rule.threshold { tree.left(node) } else { tree.right(node) }.unwrap();
    }
}

/// A classification tree over points of the plane, grown greedily by Gini impurity.
struct DecisionTree<'a> {
    plane: &'a TracedPlane,
    tree: &'a mut TracedNodes,
    t: &'a Tracer,
    points: Vec<usize>,
    labels: Vec<usize>,
    classes: usize,
    max_depth: i64,
    rules: Vec<Rule>, // indexed by node id
    splits: i64,
}

impl<'a> DecisionTree<'a> {
    fn new(
        plane: &'a TracedPlane,
        tree: &'a mut TracedNodes,
        t: &'a Tracer,
        points: Vec<usize>,
        labels: Vec<usize>,
        max_depth: i64,
    ) -> DecisionTree<'a> {
        let classes = labels.iter().max().unwrap() + 1;
        DecisionTree { plane, tree, t, points, labels, classes, max_depth, rules: Vec::new(), splits: 0 }
    }

    /// Build the subtree for the points `members`, which all lie in `bounds`, and hang it under `parent`.
    fn grow(&mut self, members: &[usize], bounds: &Bounds, depth: i64, parent: Option<Node>, side: &str) -> Node {
        let size = members.len();
        self.t.enter("grow", &[("depth", depth.into()), ("points", size.into())]);
        self.plane.path("region", &outline(bounds), true, "active");
        let counts = self.count(members);
        let prediction = majority(&counts);
        let mut split = None;
        if (counts[prediction] as usize) < size && depth < self.max_depth {
            split = self.best_split(members, bounds);
        }

        let Some(split) = split else {
            // A leaf: every point that arrives here is given the class most common among the training points.
            let node = self.tree.create_labelled(size, &(prediction + 1).to_string());
            self.tree.note(node, format!("{} of {}", counts[prediction], size));
            self.tree.mark(node, "done");
            self.rules.push(Rule { axis: None, threshold: 0.0, prediction });
            if let Some(parent) = parent {
                self.tree.set_child(parent, side, node);
            }
            self.t.exit();
            return node;
        };

        let axis = split.axis.unwrap();
        let test = format!("{} < {}", AXES[axis], decimal(split.threshold));
        let node = self.tree.create_labelled(size, &test);
        self.rules.push(Rule { axis: split.axis, threshold: split.threshold, prediction });
        if let Some(parent) = parent {
            self.tree.set_child(parent, side, node);
        }
        self.splits += 1;
        self.plane.path(
            &format!("split {}: {}", self.splits, test),
            &boundary(axis, split.threshold, bounds),
            false,
            None,
        );

        // Points that pass the test go left, the rest go right, and each side is grown on its own.
        let mut below = Vec::new();
        let mut above = Vec::new();
        for &i in members {
            if self.coordinate(i, axis) < split.threshold {
                below.push(i);
            } else {
                above.push(i);
            }
        }
        let threshold = split.threshold;
        if axis == 0 {
            let left = Bounds { x_low: bounds.x_low, x_high: threshold, y_low: bounds.y_low, y_high: bounds.y_high };
            self.grow(&below, &left, depth + 1, Some(node), "left");
            let right = Bounds { x_low: threshold, x_high: bounds.x_high, y_low: bounds.y_low, y_high: bounds.y_high };
            self.grow(&above, &right, depth + 1, Some(node), "right");
        } else {
            let left = Bounds { x_low: bounds.x_low, x_high: bounds.x_high, y_low: bounds.y_low, y_high: threshold };
            self.grow(&below, &left, depth + 1, Some(node), "left");
            let right = Bounds { x_low: bounds.x_low, x_high: bounds.x_high, y_low: threshold, y_high: bounds.y_high };
            self.grow(&above, &right, depth + 1, Some(node), "right");
        }
        self.t.exit();
        node
    }

    /// How many of the training points the tree gets wrong.
    fn training_errors(&self, root: Node) -> i64 {
        let mut wrong = 0;
        for i in 0..self.points.len() {
            if predict(self.tree, &self.rules, root, self.coordinate(i, 0), self.coordinate(i, 1), "") != self.labels[i]
            {
                wrong += 1;
            }
        }
        wrong
    }

    fn coordinate(&self, i: usize, axis: usize) -> f64 {
        if axis == 0 { self.plane.x(self.points[i]) } else { self.plane.y(self.points[i]) }
    }

    /// How many of the points belong to each class.
    fn count(&self, members: &[usize]) -> Vec<i64> {
        let mut counts = vec![0; self.classes];
        for &i in members {
            counts[self.labels[i]] += 1;
        }
        counts
    }

    /// Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
    ///
    /// The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
    /// Of equally good splits the first one tried wins. Nothing if every point is in the same place.
    fn best_split(&self, members: &[usize], bounds: &Bounds) -> Option<Rule> {
        let mut best: Option<Rule> = None;
        let mut best_impurity = 0.0;
        for axis in 0..2 {
            let mut values: Vec<f64> = members.iter().map(|&i| self.coordinate(i, axis)).collect();
            values.sort_by(|a, b| a.partial_cmp(b).unwrap());
            values.dedup();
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
                self.plane.path("candidate", &boundary(axis, threshold, bounds), false, None);
                self.t.set("impurity", impurity);
                if best.is_none() || impurity < best_impurity {
                    best = Some(Rule { axis: Some(axis), threshold, prediction: 0 });
                    best_impurity = impurity;
                    self.plane.path("best so far", &boundary(axis, threshold, bounds), false, "path");
                }
            }
        }
        if best.is_some() {
            self.plane.path("candidate", &[], false, None);
            self.plane.path("best so far", &[], false, None);
            self.t.set("impurity", best_impurity);
        }
        best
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
    let mut tree = t.nodes("tree", "tree");
    let max_depth = input["max_depth"].as_i64();
    t.set("depth limit", max_depth);

    let everything: Vec<usize> = (0..points.len()).collect();
    let whole = Bounds { x_low: plane.x_min(), x_high: plane.x_max(), y_low: plane.y_min(), y_high: plane.y_max() };
    let mut model = DecisionTree::new(&plane, &mut tree, t, points, labels, max_depth);
    let root = model.grow(&everything, &whole, 0, None, "");
    model.plane.path("region", &[], false, None);
    t.set("impurity", Json::Null);
    t.set("training errors", model.training_errors(root));
    let rules = model.rules;

    let queries = &input["queries"];
    for at in queries.as_array() {
        let query = plane.add_with(at[0].as_f64(), at[1].as_f64(), "query", "diamond");
        let answer = predict(&tree, &rules, root, at[0].as_f64(), at[1].as_f64(), "query");
        plane.group(query, answer);
    }
    if !queries.is_empty() {
        tree.drop("query");
    }
}
