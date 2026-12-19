//! Tree sort: insert every value into a binary search tree, then read the tree back in order.

use algoviz::prelude::*;

/// Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root.
fn insert(nodes: &mut TracedNodes, root: Option<Node>, value: i64) -> Node {
    let Some(root) = root else {
        let root = nodes.create(value);
        nodes.pointer("root", root);
        return root;
    };
    let mut cur = root;
    loop {
        nodes.pointer("cur", cur);
        if value < nodes.value(cur) {
            match nodes.left(cur) {
                None => {
                    let leaf = nodes.create(value);
                    nodes.set_left(cur, leaf);
                    break;
                }
                Some(left) => cur = left,
            }
        } else {
            match nodes.right(cur) {
                None => {
                    let leaf = nodes.create(value);
                    nodes.set_right(cur, leaf);
                    break;
                }
                Some(right) => cur = right,
            }
        }
    }
    nodes.drop("cur");
    root
}

/// Write the subtree's values into a from position k, smallest first. Returns the next free position.
fn write_in_order(a: &mut TracedArray, nodes: &TracedNodes, node: Option<Node>, mut k: i64) -> i64 {
    let Some(node) = node else {
        return k;
    };
    k = write_in_order(a, nodes, nodes.left(node), k);
    nodes.pointer("cur", node);
    let value = nodes.value(node);
    a.set(k, value);
    a.mark(k, "done");
    nodes.mark(node, "done");
    write_in_order(a, nodes, nodes.right(node), k + 1)
}

fn tree_sort(a: &mut TracedArray, t: &Tracer) {
    let mut nodes = t.nodes("tree", "tree");
    t.note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right");
    let mut root: Option<Node> = None;
    for i in 0..a.size() {
        a.pointer("next", i);
        let value = a.get(i);
        root = Some(insert(&mut nodes, root, value));
        a.mark(i, "visited");
    }
    a.pointer("next", -1);
    t.note("Walk the tree in order (left subtree, node, right subtree) and write each value back");
    write_in_order(a, &nodes, root, 0);
    if root.is_some() {
        nodes.drop("cur");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    tree_sort(&mut a, t);
}
