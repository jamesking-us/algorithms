//! Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.

use std::collections::BTreeMap;

use algoviz::prelude::*;

/// Join the trees of a forest, two at a time, into one Huffman tree and return its root.
///
/// Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
fn build_tree(symbols: &[u8], frequencies: &[i64], forest: &mut TracedNodes, t: &Tracer) -> Node {
    let mut made: Vec<Node> = Vec::new(); // every node by its number, which is the order of creation
    // Node numbers, lightest tree first; ties go to the older node.
    let mut pending = t.priority_queue::<usize>("pending");
    for k in 0..symbols.len() {
        let leaf = forest.create_labelled(frequencies[k], &(symbols[k] as char).to_string());
        forest.note(leaf, frequencies[k].to_string());
        made.push(leaf);
        pending.push(leaf.id(), frequencies[k]);
    }

    while pending.size() > 1 {
        let first = made[pending.pop()];
        let lighter = forest.value(first);
        let second = made[pending.pop()];
        let heavier = forest.value(second);
        let parent = forest.create(lighter + heavier); // the two lightest trees become one
        forest.set_left(parent, first);
        forest.set_right(parent, second);
        made.push(parent);
        pending.push(parent.id(), lighter + heavier);
    }
    let root = made[pending.pop()];
    forest.pointer("root", root);
    root
}

/// Read the codes off the tree: a step to the left is a 0, a step to the right is a 1.
fn assign_codes(forest: &TracedNodes, node: Node, code: &str, codes: &mut BTreeMap<u8, String>, symbols: &[u8]) {
    let Some(left) = forest.left(node) else {
        // a leaf: the path that led here is its symbol's code
        let word = if code.is_empty() {
            "0".to_string()
        } else {
            code.to_string()
        }; // a lone symbol still needs one bit
        codes.insert(symbols[node.id()], word.clone());
        forest.note(node, &word);
        forest.mark(node, "done");
        return;
    };
    assign_codes(forest, left, &format!("{code}0"), codes, symbols);
    let right = forest.right(node).unwrap();
    assign_codes(forest, right, &format!("{code}1"), codes, symbols);
}

/// Return the code of every symbol and the message written in those codes.
///
/// The message may use only the given symbols.
fn huffman(symbols: &[u8], frequencies: &[i64], message: &str, t: &Tracer) -> (BTreeMap<u8, String>, String) {
    let mut forest = t.nodes("tree", "tree");
    let root = build_tree(symbols, frequencies, &mut forest, t);
    let mut codes = BTreeMap::new();
    assign_codes(&forest, root, "", &mut codes, symbols);

    let mut total = 0; // the bits needed for a text in which every symbol appears as often as its frequency says
    let mut fixed = 0; // the same text with a code of equal length for every symbol
    let mut width = 1;
    while (1usize << width) < symbols.len() {
        width += 1;
    }
    for k in 0..symbols.len() {
        total += frequencies[k] * codes[&symbols[k]].len() as i64;
        fixed += frequencies[k] * width;
    }
    t.set("bits", total);
    t.set("fixed-length bits", fixed);

    let text = t.text("text", message);
    let mut code = t.text("code", "");
    for i in 0..text.size() {
        let symbol = text.get(i);
        code.append(&codes[&(symbol as u8)]);
    }
    let encoded = code.as_str().to_string();
    (codes, encoded)
}

pub fn run(input: &Json, t: &Tracer) {
    huffman(
        input["symbols"].as_str().as_bytes(),
        &input["frequencies"].as_i64_vec(),
        input["message"].as_str(),
        t,
    );
}
