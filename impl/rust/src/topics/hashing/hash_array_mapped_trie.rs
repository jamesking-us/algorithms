//! Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
//! level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
//! and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
//! filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
//! and shares everything else, so an older version stays valid for as long as its root is kept.

use algoviz::prelude::*;

const BITS: i64 = 2; // hash bits used per level
const FAN: i64 = 4; // slots per node: two bits choose one of four
const LEVELS: i64 = 4; // the 8-bit hash is used up after four levels

/// The kinds of node.
#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Branch,
    Leaf,
    Clash,
}

/// The 32-bit FNV-1a hash of an ASCII string.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2_166_136_261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16_777_619);
    }
    h
}

/// The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find.
fn short_hash(key: &str) -> i64 {
    (fnv1a(key) % 256) as i64
}

/// The two bits of the hash that choose a slot at this level: the lowest pair at the root.
fn slot_of(h: i64, level: i64) -> i64 {
    (h >> (BITS * level)) % FAN
}

/// How many bits are 1.
fn popcount(mut bits: i64) -> usize {
    let mut count = 0;
    while bits > 0 {
        count += (bits % 2) as usize;
        bits /= 2;
    }
    count
}

/// The bitmap as four digits, slot 0 on the left, in the order the children are drawn.
fn bitmap_text(bitmap: i64) -> String {
    (0..FAN).map(|slot| if (bitmap >> slot) & 1 == 1 { '1' } else { '0' }).collect()
}

/// The slots a hash chooses, level by level.
fn slots_text(h: i64) -> String {
    (0..LEVELS).map(|level| slot_of(h, level).to_string()).collect::<Vec<_>>().join("-")
}

/// A map from short strings to integers, with every saved version still readable.
struct Hamt {
    t: Tracer,
    nodes: TracedNodes,
    kind: Vec<Kind>, // by node number
    bitmap: Vec<i64>,
    key: Vec<String>,
    marked: Vec<Node>,
    saved: Vec<Node>, // the roots of the versions that are kept
    root: Node,
}

impl Hamt {
    fn new(t: &Tracer) -> Hamt {
        let mut nodes = t.nodes("trie", "tree");
        // The empty root, made as branch(0, []) makes a node: the struct needs its root before it has methods.
        let root = nodes.create_labelled(0, &bitmap_text(0));
        let mut hamt = Hamt {
            t: t.clone(),
            nodes,
            kind: Vec::new(),
            bitmap: Vec::new(),
            key: Vec::new(),
            marked: Vec::new(),
            saved: Vec::new(),
            root,
        };
        hamt.nodes.set_children(root, Vec::new());
        hamt.enrol(root, Kind::Branch, 0, "");
        hamt.nodes.pointer("root", root);
        hamt
    }

    /// Make a new version in which the key maps to the value. The old root is untouched.
    fn insert(&mut self, key: &str, value: i64) {
        self.clear_marks();
        let old = self.root;
        let first_new = self.kind.len(); // nodes numbered from here on are made by this insert
        self.root = self.put(old, key, value, short_hash(key), 0);
        self.nodes.pointer("root", self.root);
        self.release(old);
        if self.saved.contains(&old) {
            let copies = self.marked.clone();
            for copy in copies {
                let children = self.nodes.children(copy).to_vec();
                for child in children {
                    if child.id() < first_new {
                        self.mark(child, "tree"); // the old version has this subtree too
                    }
                }
            }
        }
    }

    /// Keep the current version. Returns its number, counting from 1.
    fn save(&mut self) -> usize {
        self.saved.push(self.root);
        self.nodes.pointer(&format!("v{}", self.saved.len()), self.root);
        self.saved.len()
    }

    /// The value of the key in a saved version, or in the current one (version 0). Nothing if it has none.
    fn get(&mut self, key: &str, version: usize) -> Option<i64> {
        self.clear_marks();
        let h = short_hash(key);
        let mut node = if version == 0 { self.root } else { self.saved[version - 1] };
        let mut level = 0;
        while self.kind[node.id()] == Kind::Branch {
            self.nodes.pointer("cur", node);
            let slot = slot_of(h, level);
            let bitmap = self.bitmap[node.id()];
            let bit = 1 << slot;
            if (bitmap & bit) == 0 {
                self.mark(node, "target");
                self.t.note(format!(
                    "Slot {slot} of bitmap {} is 0: no key whose hash goes this way is stored",
                    bitmap_text(bitmap)
                ));
                self.nodes.drop("cur");
                return None;
            }
            let index = popcount(bitmap & (bit - 1));
            self.t.note(format!(
                "Slot {slot} of bitmap {} is 1, with {index} filled before it: follow child {index}",
                bitmap_text(bitmap)
            ));
            node = self.nodes.child_at(node, index);
            level += 1;
        }
        self.nodes.pointer("cur", node);
        let entries: Vec<Node> =
            if self.kind[node.id()] == Kind::Leaf { vec![node] } else { self.nodes.children(node).to_vec() };
        let mut found: Option<i64> = None;
        for entry in entries {
            if found.is_none() && self.key[entry.id()] == key {
                self.mark(entry, "path");
                found = Some(self.nodes.value(entry));
            }
        }
        if found.is_none() {
            self.mark(node, "target");
            self.t.note(format!("The hash leads here, but the key stored here is not \"{key}\""));
        }
        self.nodes.drop("cur");
        found
    }

    fn enrol(&mut self, node: Node, kind: Kind, bitmap: i64, key: &str) -> Node {
        self.kind.push(kind);
        self.bitmap.push(bitmap);
        self.key.push(key.to_string());
        self.mark(node, "frontier");
        node
    }

    /// A new node with a child for each 1 in the bitmap, in slot order.
    fn branch(&mut self, bitmap: i64, children: Vec<Node>) -> Node {
        let node = self.nodes.create_labelled(bitmap, &bitmap_text(bitmap));
        self.nodes.set_children(node, children);
        self.enrol(node, Kind::Branch, bitmap, "")
    }

    fn leaf(&mut self, key: &str, value: i64) -> Node {
        let node = self.nodes.create_labelled(value, key);
        self.nodes.note(node, value.to_string());
        self.enrol(node, Kind::Leaf, 0, key)
    }

    /// A node for keys whose whole hashes are equal: a plain list, searched key by key.
    fn clash(&mut self, entries: Vec<Node>) -> Node {
        let node = self.nodes.create_labelled(0, "same");
        self.nodes.set_children(node, entries);
        self.enrol(node, Kind::Clash, 0, "")
    }

    /// A copy of the branch `node`, which is at `level`, with the key added or replaced below it.
    fn put(&mut self, node: Node, key: &str, value: i64, h: i64, level: i64) -> Node {
        let bitmap = self.bitmap[node.id()];
        let bit = 1 << slot_of(h, level);
        let index = popcount(bitmap & (bit - 1)); // the filled slots before this one
        let mut children = self.nodes.children(node).to_vec();
        if (bitmap & bit) == 0 {
            let added = self.leaf(key, value);
            children.insert(index, added);
            return self.branch(bitmap | bit, children);
        }
        let child = children[index];
        let replacement = match self.kind[child.id()] {
            Kind::Branch => self.put(child, key, value, h, level + 1),
            Kind::Leaf => {
                let added = self.leaf(key, value);
                if self.key[child.id()] == key { added } else { self.split(child, added, level + 1) }
            }
            Kind::Clash => {
                let mut entries: Vec<Node> =
                    self.nodes.children(child).iter().copied().filter(|entry| self.key[entry.id()] != key).collect();
                let added = self.leaf(key, value);
                entries.push(added);
                self.clash(entries)
            }
        };
        children[index] = replacement;
        self.branch(bitmap, children)
    }

    /// A subtree for two leaves whose hashes agree on every level above `level`: branch until they part.
    fn split(&mut self, old: Node, fresh: Node, level: i64) -> Node {
        if level == LEVELS {
            return self.clash(vec![old, fresh]);
        }
        let a = slot_of(short_hash(&self.key[old.id()]), level);
        let b = slot_of(short_hash(&self.key[fresh.id()]), level);
        if a == b {
            let below = self.split(old, fresh, level + 1);
            return self.branch(1 << a, vec![below]);
        }
        if a < b {
            return self.branch((1 << a) | (1 << b), vec![old, fresh]);
        }
        self.branch((1 << a) | (1 << b), vec![fresh, old])
    }

    fn reach(&self, node: Node, live: &mut [bool]) {
        if !live[node.id()] {
            live[node.id()] = true;
            for &child in self.nodes.children(node) {
                self.reach(child, live);
            }
        }
    }

    /// Free the nodes of a replaced root that no kept version and no newer root can reach.
    fn release(&mut self, old: Node) {
        let mut live = vec![false; self.kind.len()];
        self.reach(self.root, &mut live);
        for &root in &self.saved {
            self.reach(root, &mut live);
        }
        self.sweep(old, &mut live);
    }

    fn sweep(&mut self, node: Node, live: &mut [bool]) {
        if !live[node.id()] {
            live[node.id()] = true; // freed: not to be visited again
            self.nodes.free(node);
            for child in self.nodes.children(node).to_vec() {
                self.sweep(child, live);
            }
        }
    }

    fn mark(&mut self, node: Node, state: &str) {
        self.nodes.mark(node, state);
        self.marked.push(node);
    }

    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "New node");
    t.legend("tree", "Shared with the saved version");
    t.legend("path", "Found");
    t.legend("target", "Miss decided here");
    let mut hamt = Hamt::new(t);
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => {
                let key = operation[1].as_str();
                let value = operation[2].as_i64();
                t.note(format!(
                    "Insert \"{key}\" = {value}. Its hash chooses slots {}, one per level",
                    slots_text(short_hash(key))
                ));
                hamt.insert(key, value);
            }
            "save" => {
                let version = hamt.save();
                t.note(format!(
                    "Keep this version as v{version}: from now on its nodes may be shared but never changed or freed"
                ));
            }
            "get" => {
                let key = operation[1].as_str();
                let version = if operation.len() > 2 { operation[2].as_usize() } else { 0 };
                let place = if version > 0 { format!("v{version}") } else { "the current version".to_string() };
                t.note(format!("Look up \"{key}\" in {place}. Its hash chooses slots {}", slots_text(short_hash(key))));
                let value = hamt.get(key, version);
                let name = format!("\"{key}\" in {place}");
                match value {
                    Some(value) => t.set(name, value),
                    None => t.set(name, "none"),
                }
            }
            _ => {}
        }
    }
}
