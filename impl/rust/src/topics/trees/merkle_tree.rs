//! A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.

use algoviz::prelude::*;

const OFFSET: i64 = 2166136261; // where the 32-bit FNV-1a hash starts
const PRIME: i64 = 16777619; // what it multiplies by after every byte
const LEAF: i64 = 0; // the first byte hashed for a block
const INNER: i64 = 1; // the first byte hashed for a pair of hashes
const HEX: &[u8] = b"0123456789abcdef";

/// One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57.
fn mix(state: i64, byte: i64) -> i64 {
    ((state ^ byte) * PRIME) & 0xFFFFFFFF
}

/// Fold a 32-bit state into the 16 bits that this tree stores and shows.
fn fold(state: i64) -> i64 {
    (state >> 16) ^ (state & 0xFFFF)
}

/// The hash of a data block: a string of ASCII characters.
fn hash_block(block: &str) -> i64 {
    let mut state = mix(OFFSET, LEAF);
    for letter in block.bytes() {
        state = mix(state, letter as i64);
    }
    fold(state)
}

/// The hash of two hashes, in this order.
fn hash_pair(left: i64, right: i64) -> i64 {
    let mut state = mix(OFFSET, INNER);
    state = mix(state, left >> 8);
    state = mix(state, left & 0xFF);
    state = mix(state, right >> 8);
    state = mix(state, right & 0xFF);
    fold(state)
}

/// A 16-bit hash as four hexadecimal digits.
fn hex4(value: i64) -> String {
    [(value >> 12) & 15, (value >> 8) & 15, (value >> 4) & 15, value & 15]
        .iter()
        .map(|&digit| HEX[digit as usize] as char)
        .collect()
}

/// One step of an inclusion proof: a sibling, and whether it is on the left.
#[derive(Clone, Copy)]
struct Step {
    sibling: Node,
    on_left: bool,
}

/// A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
///
/// A node over n > 1 blocks puts the largest power of two below n on its left and the rest
/// on its right. A block left over at the end of a level is therefore not paired with a
/// copy of itself: it moves up unchanged until it has a partner.
struct MerkleTree {
    t: Tracer,
    nodes: TracedNodes,
    root: Option<Node>,
    leaves: Vec<Node>,          // the leaf of each block, by block number
    parents: Vec<Option<Node>>, // by node id
    sizes: Vec<i64>,            // how many blocks lie under each node, by node id
    marked: Vec<Node>,          // nodes still marked by the last operation
    compared: i64,              // how many pairs of nodes the last comparison of two trees looked at
}

impl MerkleTree {
    fn new(t: &Tracer, id: &str, blocks: &[String]) -> MerkleTree {
        let mut tree = MerkleTree {
            t: t.clone(),
            nodes: t.nodes(id, "tree"),
            root: None,
            leaves: Vec::new(),
            parents: Vec::new(),
            sizes: Vec::new(),
            marked: Vec::new(),
            compared: 0,
        };
        let root = tree.build(blocks, 0, blocks.len());
        tree.root = Some(root);
        tree.nodes.pointer("root", root);
        tree
    }

    fn root(&self) -> Node {
        self.root.unwrap()
    }

    /// The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
    ///
    /// Each step also says whether the sibling is on the left. The proof holds one hash for
    /// each level, however many blocks there are.
    fn prove(&mut self, index: usize) -> Vec<Step> {
        self.clear_marks();
        self.t
            .note(format!("Prove that block {index} is in the tree: collect the sibling of every node on the way up"));
        let mut proof = Vec::new();
        let mut shown = String::new();
        let mut node = self.leaves[index];
        self.mark(node, "target");
        while node != self.root() {
            let above = self.parents[node.id()].unwrap();
            let on_left = self.nodes.right(above) == Some(node);
            let sibling = if on_left { self.nodes.left(above) } else { self.nodes.right(above) }.unwrap();
            self.mark(sibling, "frontier");
            proof.push(Step { sibling, on_left });
            shown += &format!(
                "{}{}{}",
                if shown.is_empty() { "" } else { ", " },
                if on_left { "left " } else { "right " },
                hex4(self.nodes.peek(sibling))
            );
            self.t.set("proof", shown.as_str());
            node = above;
            self.mark(node, "path");
        }
        proof
    }

    /// Does `block` with this proof lead to the root?
    ///
    /// The answer comes from the block, the proof hashes and the root hash only. `index` is
    /// used just to show the verdict on the leaf that the proof was made for.
    fn verify(&mut self, index: usize, block: &str, proof: &[Step]) -> bool {
        self.t.note(format!("Verify \"{block}\": hash it, then combine with each proof hash in turn"));
        let mut current = hash_block(block);
        self.t.set("hash", hex4(current));
        for step in proof {
            let other = self.nodes.value(step.sibling);
            current = if step.on_left { hash_pair(other, current) } else { hash_pair(current, other) };
            self.t.set("hash", hex4(current));
        }
        let expected = self.nodes.value(self.root());
        let accepted = current == expected;
        if accepted {
            self.t
                .note(format!("{} is the root: \"{block}\" is the block that was hashed into the tree", hex4(current)));
            self.mark(self.leaves[index], "done");
        } else {
            self.t.note(format!(
                "{} is not the root {}: \"{block}\" is not what was hashed into the tree",
                hex4(current),
                hex4(expected)
            ));
            self.mark(self.leaves[index], "rejected");
        }
        accepted
    }

    /// The numbers of the blocks in which a tree over equally many blocks differs from this one.
    fn differences(&mut self, other: &MerkleTree) -> Vec<i64> {
        self.clear_marks();
        self.t.note("Compare the two trees from the roots down: equal hashes mean equal blocks below");
        let mut found = Vec::new();
        self.compared = 0;
        self.compare(self.root(), other, other.root(), 0, &mut found);
        found
    }

    /// Build the subtree over `count` blocks starting at block `first`. Returns its top node.
    fn build(&mut self, blocks: &[String], first: usize, count: usize) -> Node {
        if count == 1 {
            let block = &blocks[first];
            let leaf = self.create(hash_block(block), 1);
            self.nodes.note(leaf, block);
            self.leaves.push(leaf);
            return leaf;
        }
        let mut half = 1;
        while half * 2 < count {
            half *= 2;
        }
        let left = self.build(blocks, first, half);
        let right = self.build(blocks, first + half, count - half);
        if count - half < half {
            self.t.note(format!(
                "The left side takes {half} of these {count} blocks and the right side the other {}: the shorter subtree is paired as it is, not padded with copies",
                count - half
            ));
        }
        let left_hash = self.nodes.value(left);
        let right_hash = self.nodes.value(right);
        let top = self.create(hash_pair(left_hash, right_hash), count as i64);
        self.nodes.set_right(top, right);
        self.nodes.set_left(top, left);
        self.parents[left.id()] = Some(top);
        self.parents[right.id()] = Some(top);
        top
    }

    /// Compare two nodes in the same place in the two trees, over the blocks from `first` on.
    fn compare(&mut self, mine: Node, other: &MerkleTree, theirs: Node, first: i64, found: &mut Vec<i64>) {
        let my_hash = self.nodes.value(mine);
        let their_hash = other.nodes.value(theirs);
        self.compared += 1;
        self.t.set("compared", self.compared);
        if my_hash == their_hash {
            // Everything below is the same: there is nothing to look for here.
            self.mark(mine, "rejected");
            other.nodes.mark(theirs, "rejected");
            return;
        }
        let Some(left) = self.nodes.left(mine) else {
            self.mark(mine, "target");
            other.nodes.mark(theirs, "target");
            found.push(first);
            self.t.note(format!("Block {first} differs"));
            return;
        };
        self.mark(mine, "path");
        other.nodes.mark(theirs, "path");
        self.compare(left, other, other.nodes.left(theirs).unwrap(), first, found);
        let right = self.nodes.right(mine).unwrap();
        self.compare(right, other, other.nodes.right(theirs).unwrap(), first + self.sizes[left.id()], found);
    }

    /// A new node that holds a hash and stands over `size` blocks.
    fn create(&mut self, value: i64, size: i64) -> Node {
        self.parents.push(None);
        self.sizes.push(size);
        self.nodes.create_labelled(value, &hex4(value))
    }

    /// Mark a node until the next operation clears it.
    fn mark(&mut self, node: Node, state: &str) {
        self.nodes.mark(node, state);
        if !self.marked.contains(&node) {
            self.marked.push(node);
        }
    }

    /// Remove the marks the last operation left.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let blocks = input["blocks"].as_string_vec();
    let mut tree = MerkleTree::new(t, "tree", &blocks);
    t.set("root", hex4(tree.nodes.peek(tree.root())));
    let mut proved = 0; // the block that the last proof was made for
    let mut proof: Vec<Step> = Vec::new();
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "prove" => {
                proved = operation[1].as_usize();
                proof = tree.prove(proved);
            }
            "verify" => {
                tree.verify(proved, operation[1].as_str(), &proof);
            }
            _ => {}
        }
    }
    // A second tree over as many blocks, to be compared with the first.
    let copy = input["copy"].as_string_vec();
    if copy.len() == blocks.len() {
        let other = MerkleTree::new(t, "copy", &copy);
        tree.differences(&other);
    }
}
