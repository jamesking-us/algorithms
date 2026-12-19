//! A treap: a binary search tree by key that is at the same time a heap by random priority.

use algoviz::prelude::*;

const PRIORITY_BOUND: i64 = 100; // priorities are drawn below this: small enough to read beside a node

/// Keys in a binary search tree in which every node also has a random priority.
///
/// Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
/// to the right. By priority it is a heap: no node has a higher priority than its parent.
/// The keys and priorities together fix the shape, whatever order the keys arrive in.
struct Treap {
    t: Tracer,
    prng: Prng,
    nodes: TracedNodes,
    root: Option<Node>,
    priorities: Vec<i64>, // the priority of each node, by node id
}

impl Treap {
    fn new(t: &Tracer, prng: Prng) -> Treap {
        Treap { t: t.clone(), prng, nodes: t.nodes("tree", "tree"), root: None, priorities: Vec::new() }
    }

    /// Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            let root = self.create(key);
            self.root = Some(root);
            self.nodes.pointer("root", root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        let mut path: Vec<Node> = Vec::new();
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                self.nodes.drop("cur");
                return false;
            }
            path.push(node);
            cur = if key < here { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        let node = self.create(key);
        let last = *path.last().unwrap();
        if key < self.nodes.peek(last) {
            self.nodes.set_left(last, node);
        } else {
            self.nodes.set_right(last, node);
        }
        self.nodes.pointer("cur", node);

        // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
        while let Some(&parent) = path.last() {
            if self.priority(node) <= self.priority(parent) {
                break;
            }
            path.pop();
            let side = if self.nodes.left(parent) == Some(node) { "right" } else { "left" };
            self.t.note(format!(
                "{} has priority {}, higher than {} of its parent {}: rotate {side} at {}",
                self.nodes.peek(node),
                self.priority(node),
                self.priority(parent),
                self.nodes.peek(parent),
                self.nodes.peek(parent)
            ));
            self.rotate_up(node, parent, path.last().copied());
        }
        self.nodes.drop("cur");
        true
    }

    /// Rotate the key's node down until it is a leaf, then cut it off. False if it was not there.
    fn remove(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            return false;
        }
        let mut parent: Option<Node> = None;
        let mut cur = self.root;
        while let Some(node) = cur {
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                break;
            }
            parent = Some(node);
            cur = if key < here { self.nodes.left(node) } else { self.nodes.right(node) };
        }
        let Some(node) = cur else {
            self.nodes.drop("cur");
            return false;
        };

        // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
        while self.nodes.left(node).is_some() || self.nodes.right(node).is_some() {
            let child;
            match (self.nodes.left(node), self.nodes.right(node)) {
                (Some(left), None) => {
                    child = left;
                    self.t.note(format!("Remove {key}: lift {}, its only child", self.nodes.peek(child)));
                }
                (None, Some(right)) => {
                    child = right;
                    self.t.note(format!("Remove {key}: lift {}, its only child", self.nodes.peek(child)));
                }
                (Some(left), Some(right)) => {
                    child = if self.priority(left) >= self.priority(right) { left } else { right };
                    self.t.note(format!(
                        "Remove {key}: lift {}, the child with the higher priority ({} on the left, {} on the right)",
                        self.nodes.peek(child),
                        self.priority(left),
                        self.priority(right)
                    ));
                }
                (None, None) => unreachable!(),
            }
            self.rotate_up(child, node, parent);
            parent = Some(child);
        }
        match parent {
            None => {
                self.root = None;
                self.nodes.pointer("root", None);
            }
            Some(parent) if self.nodes.left(parent) == Some(node) => self.nodes.set_left(parent, None),
            Some(parent) => self.nodes.set_right(parent, None),
        }
        self.nodes.drop("cur");
        self.nodes.free(node);
        true
    }

    /// Is the key in the tree? The same search as in any binary search tree.
    fn contains(&mut self, key: i64) -> bool {
        if self.root.is_none() {
            return false;
        }
        let mut cur = self.root;
        let mut found = false;
        while let Some(node) = cur {
            if found {
                break;
            }
            self.nodes.pointer("cur", node);
            let here = self.nodes.value(node);
            if key == here {
                found = true;
            } else if key < here {
                cur = self.nodes.left(node);
            } else {
                cur = self.nodes.right(node);
            }
        }
        self.nodes.drop("cur");
        found
    }

    fn priority(&self, node: Node) -> i64 {
        self.priorities[node.id()]
    }

    /// The number of levels in the tree, untraced.
    fn height(&self) -> i64 {
        let mut tallest = 0;
        let mut stack: Vec<(Node, i64)> = Vec::new();
        if let Some(root) = self.root {
            stack.push((root, 1));
        }
        while let Some((node, level)) = stack.pop() {
            tallest = tallest.max(level);
            for child in [self.nodes.left(node), self.nodes.right(node)].into_iter().flatten() {
                stack.push((child, level + 1));
            }
        }
        tallest
    }

    /// Rotate `node` over its parent, then hang it where the parent was: under `above`, or as the root.
    fn rotate_up(&mut self, node: Node, parent: Node, above: Option<Node>) {
        if self.nodes.left(parent) == Some(node) {
            let between = self.nodes.right(node);
            self.nodes.set_left(parent, between); // the keys between the two change sides
            self.nodes.set_right(node, parent);
        } else {
            let between = self.nodes.left(node);
            self.nodes.set_right(parent, between); // the keys between the two change sides
            self.nodes.set_left(node, parent);
        }
        match above {
            None => {
                self.root = Some(node);
                self.nodes.pointer("root", node);
            }
            Some(above) if self.nodes.left(above) == Some(parent) => self.nodes.set_left(above, node),
            Some(above) => self.nodes.set_right(above, node),
        }
    }

    /// A new node with the next random priority, shown beside it.
    fn create(&mut self, key: i64) -> Node {
        let priority = self.prng.next_int(PRIORITY_BOUND);
        self.priorities.push(priority);
        let node = self.nodes.create(key);
        self.nodes.note(node, format!("p={priority}"));
        node
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let prng = Prng::new(input["seed"].as_u64());
    let mut tree = Treap::new(t, prng);
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(key);
            }
            "contains" => {
                tree.contains(key);
            }
            "remove" => {
                tree.remove(key);
            }
            _ => {}
        }
        t.set("height", tree.height());
    }
}
