//! Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
//! that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
//! hash of one file, and every node above is the hash of its two children. Compare the roots; where two
//! hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
//! down to the children, until it reaches the files that differ.

use algoviz::prelude::*;

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
fn fold16(h: u32) -> i64 {
    ((h >> 16) ^ (h % 65536)) as i64
}

/// A 16-bit hash as four hexadecimal digits.
fn hex4(h: i64) -> String {
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    let mut shift = 12;
    while shift >= 0 {
        out.push(digits[((h >> shift) % 16) as usize] as char);
        shift -= 4;
    }
    out
}

/// A hash tree over the slots of a fixed list of file names. The shape depends only on the number of
/// names, so two machines that agree on the names build trees whose nodes correspond one to one. Nodes
/// are numbered in the order they are finished: children before their parent, the root last.
struct HashTree {
    hash: Vec<i64>,
    left: Vec<Option<usize>>, // the children of a node, or None for a leaf
    right: Vec<Option<usize>>,
    file: Vec<usize>, // the first file under a node: for a leaf, its own
    root: usize,
}

impl HashTree {
    fn new(names: &[String], contents: &[String]) -> HashTree {
        let mut tree = HashTree { hash: Vec::new(), left: Vec::new(), right: Vec::new(), file: Vec::new(), root: 0 };
        tree.root = tree.build(names, contents, 0, names.len());
        tree
    }

    fn size(&self) -> usize {
        self.hash.len()
    }

    /// Build the subtree over `count` files starting at file `first`. Return its top node.
    fn build(&mut self, names: &[String], contents: &[String], first: usize, count: usize) -> usize {
        if count == 1 {
            // A leaf hashes the name with the content; a file that is absent has empty content.
            return self.add(fold16(fnv1a(&format!("{}={}", names[first], contents[first]))), None, None, first);
        }
        let half = count.div_ceil(2);
        let left = self.build(names, contents, first, half);
        let right = self.build(names, contents, first + half, count - half);
        let h = fold16(fnv1a(&format!("{}{}", hex4(self.hash[left]), hex4(self.hash[right]))));
        self.add(h, Some(left), Some(right), first)
    }

    fn add(&mut self, h: i64, left: Option<usize>, right: Option<usize>, file: usize) -> usize {
        self.hash.push(h);
        self.left.push(left);
        self.right.push(right);
        self.file.push(file);
        self.hash.len() - 1
    }
}

/// Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf.
fn draw(tree: &HashTree, names: &[String], nodes: &mut TracedNodes) -> Vec<Node> {
    let mut picture: Vec<Node> = Vec::new();
    for k in 0..tree.size() {
        let node = nodes.create_labelled(tree.hash[k], &hex4(tree.hash[k]));
        match (tree.left[k], tree.right[k]) {
            (Some(left), Some(right)) => {
                nodes.set_left(node, picture[left]);
                nodes.set_right(node, picture[right]);
            }
            _ => nodes.note(node, &names[tree.file[k]]),
        }
        picture.push(node);
    }
    picture
}

struct Sync<'a> {
    ours: &'a HashTree,
    theirs: &'a HashTree,
    picture: &'a [Node],
    nodes: &'a TracedNodes,
    t: &'a Tracer,
    compared: i64,         // how many hashes have been asked for and compared
    differing: Vec<usize>, // the files found to differ
}

impl Sync<'_> {
    /// Compare one node of our tree with the same node of theirs, and go down only if they differ.
    fn compare(&mut self, node: usize) {
        let mine = self.nodes.value(self.picture[node]);
        let yours = self.theirs.hash[node]; // in a real sync this is one request to the other machine
        self.compared += 1;
        self.t.set("their hash", hex4(yours));
        self.t.set("hashes compared", self.compared);
        if mine == yours {
            self.nodes.mark(self.picture[node], "done"); // everything below is the same: skip it
        } else if let (Some(left), Some(right)) = (self.ours.left[node], self.ours.right[node]) {
            self.nodes.mark(self.picture[node], "path");
            self.compare(left);
            self.compare(right);
        } else {
            self.nodes.mark(self.picture[node], "target");
            self.differing.push(self.ours.file[node]);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Same hash: skip everything below");
    t.legend("path", "Hashes differ: look below");
    t.legend("target", "This file differs");
    let names = input["names"].as_string_vec();
    let our_files = input["ours"].as_string_vec();
    let their_files = input["theirs"].as_string_vec();
    let ours = HashTree::new(&names, &our_files);
    let theirs = HashTree::new(&names, &their_files);
    let mut nodes = t.nodes("our tree", "tree");
    let picture = draw(&ours, &names, &mut nodes);
    let mut sync =
        Sync { ours: &ours, theirs: &theirs, picture: &picture, nodes: &nodes, t, compared: 0, differing: Vec::new() };
    sync.compare(ours.root);
    let files = names.len().to_string();
    if sync.differing.is_empty() {
        t.note(format!("The roots are equal, so all {files} files are: one comparison instead of {files}"));
        return;
    }
    let mut found = String::new();
    for &file in &sync.differing {
        if our_files[file].is_empty() {
            t.note(format!("File {} exists only on their side: fetch it", names[file]));
        } else if their_files[file].is_empty() {
            t.note(format!("File {} exists only on our side: send it", names[file]));
        }
        if !found.is_empty() {
            found += ", ";
        }
        found += &names[file];
    }
    t.note(format!(
        "{} hashes compared to find {} of {files} files that differ ({found}). Comparing the hash of every file takes \
         {files}",
        sync.compared,
        sync.differing.len()
    ));
}
