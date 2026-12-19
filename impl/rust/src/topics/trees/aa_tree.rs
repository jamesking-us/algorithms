//! An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.

use algoviz::prelude::*;

/// Keys in a binary search tree that obeys Andersson's level rules.
///
/// 1. A leaf has level 1.
/// 2. A left child has a level one less than its parent's.
/// 3. A right child has the same level as its parent or one less; a right grandchild has a
///    smaller level than its grandparent.
/// 4. A node above level 1 has two children.
///
/// A right child on its parent's level is a horizontal link: the two nodes together are a
/// 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
/// only right children may be red.
struct AaTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    level: Vec<i64>, // the level of each node, by node id
    red: Vec<bool>,  // how each node is painted, by node id
}

impl AaTree {
    fn new(t: &Tracer) -> AaTree {
        AaTree { t: t.clone(), nodes: t.nodes("tree", "tree"), root: None, level: Vec::new(), red: Vec::new() }
    }

    /// Add a key as a new leaf, then skew and split every node on the way back up. False if it was there.
    fn insert(&mut self, key: i64) -> bool {
        let count = self.level.len();
        let top = self.insert_at(self.root, key);
        self.nodes.drop("cur");
        if Some(top) != self.root {
            self.root = Some(top);
            self.nodes.pointer("root", top);
        }
        self.paint(self.root, 0);
        self.level.len() > count
    }

    /// Is the key in the tree? The search of any binary search tree; levels play no part.
    fn contains(&mut self, key: i64) -> bool {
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

    /// An empty place is level 0.
    fn level_of(&self, node: Option<Node>) -> i64 {
        match node {
            None => 0,
            Some(node) => self.level[node.id()],
        }
    }

    /// Insert into the subtree under `node`, and return the node now at the top of that subtree.
    fn insert_at(&mut self, node: Option<Node>, key: i64) -> Node {
        let Some(mut node) = node else {
            return self.create(key);
        };
        self.nodes.pointer("cur", node);
        let here = self.nodes.value(node);
        if key == here {
            return node;
        }
        if key < here {
            let child = self.insert_at(self.nodes.left(node), key);
            if Some(child) != self.nodes.left(node) {
                self.nodes.set_left(node, child);
            }
        } else {
            let child = self.insert_at(self.nodes.right(node), key);
            if Some(child) != self.nodes.right(node) {
                self.nodes.set_right(node, child);
            }
        }
        self.nodes.pointer("cur", node);
        node = self.skew(node);
        node = self.split(node);
        node
    }

    /// A left child on its parent's level is a horizontal link pointing the wrong way: rotate right.
    fn skew(&mut self, node: Node) -> Node {
        let Some(left) = self.nodes.left(node) else {
            return node;
        };
        if self.level_of(Some(left)) != self.level_of(Some(node)) {
            return node;
        }
        self.t.note(format!(
            "Skew: {} is a left child on the level of {}: rotate right",
            self.nodes.peek(left),
            self.nodes.peek(node)
        ));
        let between = self.nodes.right(left);
        self.nodes.set_left(node, between);
        self.nodes.set_right(left, node);
        left
    }

    /// Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level.
    fn split(&mut self, node: Node) -> Node {
        let Some(right) = self.nodes.right(node) else {
            return node;
        };
        if self.level_of(self.nodes.right(right)) != self.level_of(Some(node)) {
            return node;
        }
        self.t.note(format!(
            "Split: {}, {} and {} are on one level: rotate left and lift {}",
            self.nodes.peek(node),
            self.nodes.peek(right),
            self.nodes.peek(self.nodes.right(right).unwrap()),
            self.nodes.peek(right)
        ));
        let between = self.nodes.left(right);
        self.nodes.set_right(node, between);
        self.nodes.set_left(right, node);
        self.level[right.id()] += 1;
        let level = self.level[right.id()];
        self.nodes.note(right, format!("L{level}"));
        right
    }

    /// A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red.
    fn create(&mut self, key: i64) -> Node {
        let node = self.nodes.create(key);
        self.level.push(1);
        self.red.push(true);
        self.nodes.note(node, "L1");
        self.nodes.colour(node, "red");
        node
    }

    /// Paint red each node on the level of its parent, and black every other, where that has changed.
    fn paint(&mut self, node: Option<Node>, above: i64) {
        let Some(node) = node else {
            return;
        };
        let id = node.id();
        let red = self.level[id] == above;
        if red != self.red[id] {
            self.red[id] = red;
            self.nodes.colour(node, if red { "red" } else { "black" });
        }
        self.paint(self.nodes.left(node), self.level[id]);
        self.paint(self.nodes.right(node), self.level[id]);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = AaTree::new(t);
    for operation in input["operations"].as_array() {
        let key = operation[1].as_i64();
        match operation[0].as_str() {
            "insert" => {
                tree.insert(key);
            }
            "contains" => {
                tree.contains(key);
            }
            _ => {}
        }
    }
}
