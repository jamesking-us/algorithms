//! Binary tree traversals: the four standard orders in which to visit every node of a tree.

use std::collections::VecDeque;

use algoviz::prelude::*;

struct BinaryTreeTraversals {
    t: Tracer,
    nodes: TracedNodes,
    order: TracedList<i64>,
    root: Option<Node>,
}

impl BinaryTreeTraversals {
    /// Build the tree from its level order, with null wherever a child is missing.
    fn new(t: &Tracer, values: &Json) -> BinaryTreeTraversals {
        let mut tree =
            BinaryTreeTraversals { t: t.clone(), nodes: t.nodes("tree", "tree"), order: t.list("order"), root: None };
        let count = values.len();
        if count == 0 || values[0].is_null() {
            return tree;
        }
        let root = tree.nodes.create(values[0].as_i64());
        tree.root = Some(root);
        tree.nodes.pointer("root", root);
        let mut parents: VecDeque<Node> = VecDeque::from([root]); // nodes whose children have not been read yet
        let mut i = 1;
        while i < count && !parents.is_empty() {
            let parent = parents.pop_front().unwrap();
            if !values[i].is_null() {
                let child = tree.nodes.create(values[i].as_i64());
                tree.nodes.set_left(parent, child);
                parents.push_back(child);
            }
            i += 1;
            if i < count && !values[i].is_null() {
                let child = tree.nodes.create(values[i].as_i64());
                tree.nodes.set_right(parent, child);
                parents.push_back(child);
            }
            i += 1;
        }
        tree
    }

    /// Write the node's value to the output.
    fn visit(&mut self, node: Node) {
        let value = self.nodes.value(node);
        self.order.append(value);
        self.nodes.mark(node, "visited");
    }

    /// The node first, then everything to its left, then everything to its right.
    fn preorder(&mut self, node: Option<Node>) {
        let Some(node) = node else {
            return;
        };
        self.t.enter("preorder", &[("node", self.nodes.peek(node).into())]);
        self.nodes.mark(node, "active");
        self.visit(node);
        self.preorder(self.nodes.left(node));
        self.preorder(self.nodes.right(node));
        self.t.exit();
    }

    /// Everything to the left, then the node, then everything to its right.
    fn inorder(&mut self, node: Option<Node>) {
        let Some(node) = node else {
            return;
        };
        self.t.enter("inorder", &[("node", self.nodes.peek(node).into())]);
        self.nodes.mark(node, "active");
        self.inorder(self.nodes.left(node));
        self.visit(node);
        self.inorder(self.nodes.right(node));
        self.t.exit();
    }

    /// Everything to the left, then everything to the right, and the node last.
    fn postorder(&mut self, node: Option<Node>) {
        let Some(node) = node else {
            return;
        };
        self.t.enter("postorder", &[("node", self.nodes.peek(node).into())]);
        self.nodes.mark(node, "active");
        self.postorder(self.nodes.left(node));
        self.postorder(self.nodes.right(node));
        self.visit(node);
        self.t.exit();
    }

    /// Level by level from the top, each level from left to right.
    fn levelorder(&mut self) {
        let Some(root) = self.root else {
            return;
        };
        let mut queue = self.t.queue::<i64>("queue"); // shows the values of the waiting nodes
        let mut waiting: VecDeque<Node> = VecDeque::from([root]); // the waiting nodes themselves, in the same order
        queue.push(self.nodes.peek(root));
        self.nodes.mark(root, "frontier");
        while let Some(node) = waiting.pop_front() {
            queue.pop();
            self.visit(node);
            for child in [self.nodes.left(node), self.nodes.right(node)].into_iter().flatten() {
                waiting.push_back(child);
                queue.push(self.nodes.peek(child));
                self.nodes.mark(child, "frontier");
            }
        }
    }

    /// Run one traversal by name and return the values in the order they were visited.
    fn traverse(&mut self, name: &str) -> Vec<i64> {
        match name {
            "preorder" => {
                self.t.note("Pre-order: visit the node, then its left subtree, then its right subtree");
                self.preorder(self.root);
            }
            "inorder" => {
                self.t.note("In-order: visit the left subtree, then the node, then its right subtree");
                self.inorder(self.root);
            }
            "postorder" => {
                self.t.note("Post-order: visit the left subtree, then the right subtree, then the node");
                self.postorder(self.root);
            }
            "levelorder" => {
                self.t.note("Level order: visit the nodes in the order they join the queue");
                self.levelorder();
            }
            _ => {}
        }
        self.order.items().to_vec()
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = BinaryTreeTraversals::new(t, &input["tree"]);
    tree.traverse(input["traversal"].as_str());
}
