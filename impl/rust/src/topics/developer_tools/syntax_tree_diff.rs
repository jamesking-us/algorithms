//! Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
//! not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
//! matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
//! node of the same kind that shares the largest part of its children. What the matching leaves over is
//! the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
//! update, and a matched node in another place is a move.

use algoviz::prelude::*;

fn at(i: i64) -> usize {
    i as usize
}

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty, and
/// children in order. The hash of a node covers its whole subtree.
struct Tree {
    parent: Vec<i64>,
    kind: Vec<String>,
    name: Vec<String>,
    children: Vec<Vec<i64>>,
    hash: Vec<u32>,
}

impl Tree {
    fn new(spec: &Json) -> Tree {
        let mut tree =
            Tree { parent: Vec::new(), kind: Vec::new(), name: Vec::new(), children: Vec::new(), hash: Vec::new() };
        for node in spec.as_array() {
            tree.parent.push(node[0].as_i64()); // every parent comes before its children
            tree.kind.push(node[1].as_str().to_string());
            tree.name.push(node[2].as_str().to_string());
        }
        tree.children = vec![Vec::new(); tree.parent.len()];
        for k in 1..tree.size() {
            let p = tree.parent[at(k)];
            tree.children[at(p)].push(k);
        }
        tree.hash = vec![0; tree.parent.len()];
        for k in (0..tree.size()).rev() {
            let mut text = format!("{}:{}", tree.kind[at(k)], tree.name[at(k)]);
            for &child in &tree.children[at(k)] {
                text += &format!(",{}", tree.hash[at(child)]);
            }
            tree.hash[at(k)] = fnv1a(&text);
        }
        tree
    }

    fn size(&self) -> i64 {
        self.parent.len() as i64
    }

    /// How many children node k has.
    fn count(&self, k: i64) -> i64 {
        self.children[at(k)].len() as i64
    }

    fn label(&self, k: i64) -> &str {
        if self.name[at(k)].is_empty() { &self.kind[at(k)] } else { &self.name[at(k)] }
    }
}

fn draw(tree: &Tree, nodes: &mut TracedNodes) -> Vec<Node> {
    let mut picture = Vec::new();
    for k in 0..tree.size() {
        picture.push(nodes.create_labelled(k, tree.label(k)));
    }
    for k in 0..tree.size() {
        if tree.children[at(k)].is_empty() {
            continue;
        }
        let below: Vec<Node> = tree.children[at(k)].iter().map(|&child| picture[at(child)]).collect();
        nodes.set_children(picture[at(k)], below);
    }
    picture
}

/// One step of the edit script: what is done.
struct Edit {
    what: &'static str,
}

struct Diff<'a> {
    old: &'a Tree,
    new: &'a Tree,
    old_nodes: &'a TracedNodes,
    new_nodes: &'a TracedNodes,
    old_picture: Vec<Node>,
    new_picture: Vec<Node>,
    script: &'a mut TracedGrid,
    to_new: Vec<i64>, // the new node each old node is matched with, or -1
    to_old: Vec<i64>,
    edits: Vec<Edit>,
}

impl Diff<'_> {
    fn run(mut self) -> Vec<Edit> {
        self.top_down(0);
        self.bottom_up(0);
        let stays = self.to_old[0] == 0;
        self.describe(0, stays);
        self.remove(0);
        self.edits
    }

    fn pair(&mut self, a: i64, b: i64, state: &str) {
        self.to_new[at(a)] = b;
        self.to_old[at(b)] = a;
        self.old_nodes.mark(self.old_picture[at(a)], state);
        self.new_nodes.mark(self.new_picture[at(b)], state);
    }

    /// Two identical subtrees: every node is matched with the node in the same place.
    fn pair_subtrees(&mut self, a: i64, b: i64) {
        self.pair(a, b, "done");
        for i in 0..self.old.count(a) {
            self.pair_subtrees(self.old.children[at(a)][at(i)], self.new.children[at(b)][at(i)]);
        }
    }

    /// Is nothing in the subtree of new node b matched yet?
    fn untouched(&self, b: i64) -> bool {
        if self.to_old[at(b)] >= 0 {
            return false;
        }
        for &child in &self.new.children[at(b)] {
            if !self.untouched(child) {
                return false;
            }
        }
        true
    }

    /// Match the subtree of old node a whole if the new tree holds the same subtree, and look inside it if
    /// not. A single leaf says too little to be matched this way, unless it is the root.
    fn top_down(&mut self, a: i64) {
        if self.old.count(a) > 0 || self.old.parent[at(a)] < 0 {
            for b in 0..self.new.size() {
                if self.new.hash[at(b)] == self.old.hash[at(a)] && self.untouched(b) {
                    self.pair_subtrees(a, b);
                    return;
                }
            }
        }
        let old = self.old;
        for &child in &old.children[at(a)] {
            self.top_down(child);
        }
    }

    /// How many children of old node a have a counterpart among the children of new node b: the child they
    /// are matched with, or an identical leaf that is still free.
    fn common(&self, a: i64, b: i64) -> i64 {
        let mut taken = vec![false; at(self.new.count(b))];
        let mut count = 0;
        for &child in &self.old.children[at(a)] {
            if self.to_new[at(child)] >= 0 {
                if self.new.parent[at(self.to_new[at(child)])] == b {
                    count += 1;
                }
                continue;
            }
            for j in 0..self.new.count(b) {
                let other = self.new.children[at(b)][at(j)];
                if !taken[at(j)] && self.to_old[at(other)] < 0 && self.new.hash[at(other)] == self.old.hash[at(child)] {
                    taken[at(j)] = true;
                    count += 1;
                    break;
                }
            }
        }
        count
    }

    /// Nodes a and b are matched. Pair off their children that are still free: first the identical ones,
    /// then those of the same kind, in order, and so on down. A pair that is not identical will show up as
    /// an update.
    fn adopt(&mut self, a: i64, b: i64) {
        let (old, new) = (self.old, self.new);
        for exact in [true, false] {
            for &child in &old.children[at(a)] {
                if self.to_new[at(child)] >= 0 {
                    continue;
                }
                for &other in &new.children[at(b)] {
                    if self.to_old[at(other)] >= 0 || new.kind[at(other)] != old.kind[at(child)] {
                        continue;
                    }
                    if exact && new.hash[at(other)] != old.hash[at(child)] {
                        continue;
                    }
                    self.pair(child, other, "visited");
                    self.adopt(child, other);
                    break;
                }
            }
        }
    }

    /// After its children, match old node a with the free new node of the same kind that shares the largest
    /// part of its children, if that is at least half.
    fn bottom_up(&mut self, a: i64) {
        let (old, new) = (self.old, self.new);
        for &child in &old.children[at(a)] {
            self.bottom_up(child);
        }
        if self.to_new[at(a)] >= 0 || old.count(a) == 0 {
            return;
        }
        let mine = old.count(a);
        let mut best = -1;
        let mut best_common = 0;
        for b in 0..new.size() {
            if self.to_old[at(b)] >= 0 || new.kind[at(b)] != old.kind[at(a)] {
                continue;
            }
            let shared = self.common(a, b);
            let theirs = new.count(b);
            // the share is 2 * shared / (mine + theirs); compare two shares without dividing
            if 4 * shared >= mine + theirs
                && (best < 0 || shared * (mine + new.count(best)) > best_common * (mine + theirs))
            {
                best = b;
                best_common = shared;
            }
        }
        if best >= 0 {
            self.pair(a, best, "visited");
            self.adopt(a, best);
        }
    }

    /// Which children of new node b can stay where they are: of those that were children of old node a, a
    /// longest run that is still in its old order. The others have to be moved.
    fn stay(&self, a: i64, b: i64) -> Vec<bool> {
        let kids = &self.new.children[at(b)];
        let count = kids.len();
        let mut was = vec![-1i64; count]; // the place each child had among the children of a, or -1
        for j in 0..count {
            let partner = self.to_old[at(kids[j])];
            if a >= 0 && partner >= 0 && self.old.parent[at(partner)] == a {
                let siblings = &self.old.children[at(a)];
                was[j] = siblings.iter().position(|&s| s == partner).unwrap_or(siblings.len()) as i64;
            }
        }
        let mut longest = vec![0i64; count]; // the longest rising run that ends at child j
        let mut before = vec![-1i64; count];
        let mut end: i64 = -1;
        for j in 0..count {
            if was[j] < 0 {
                continue;
            }
            longest[j] = 1;
            for i in 0..j {
                if was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j] {
                    longest[j] = longest[i] + 1;
                    before[j] = i as i64;
                }
            }
            if end < 0 || longest[j] > longest[at(end)] {
                end = j as i64;
            }
        }
        let mut keep = vec![false; count];
        while end >= 0 {
            keep[at(end)] = true;
            end = before[at(end)];
        }
        keep
    }

    fn edit(&mut self, what: &'static str, a: i64, b: i64, text: &str, state: &str) {
        self.edits.push(Edit { what });
        if a >= 0 {
            self.old_nodes.mark(self.old_picture[at(a)], state);
        }
        if b >= 0 {
            self.new_nodes.mark(self.new_picture[at(b)], state);
        }
        let row = self.script.add_labelled_row(text);
        self.script.set(row, 0, self.edits.len());
    }

    /// Write the edits that produce new node b and everything below it.
    fn describe(&mut self, b: i64, stays: bool) {
        let (old, new) = (self.old, self.new);
        let a = self.to_old[at(b)];
        if a < 0 {
            self.edit("insert", -1, b, &format!("insert {}", new.label(b)), "target");
        } else {
            if old.name[at(a)] != new.name[at(b)] {
                self.edit("update", a, b, &format!("update {} to {}", old.label(a), new.label(b)), "path");
            }
            if !stays {
                self.edit("move", a, b, &format!("move {}", new.label(b)), "frontier");
            }
        }
        let keep = self.stay(a, b);
        for j in 0..new.count(b) {
            self.describe(new.children[at(b)][at(j)], keep[at(j)]);
        }
    }

    /// Delete what is left of the old tree: the nodes nothing was matched with, children first.
    fn remove(&mut self, a: i64) {
        let old = self.old;
        for &child in &old.children[at(a)] {
            self.remove(child);
        }
        if self.to_new[at(a)] < 0 {
            self.edit("delete", a, -1, &format!("delete {}", old.label(a)), "target");
        }
    }
}

/// The length of a longest common subsequence of two lists of lines: what a line diff keeps.
fn common_lines(a: &[String], b: &[String]) -> i64 {
    let mut longest = vec![vec![0i64; b.len() + 1]; a.len() + 1];
    for i in (0..a.len()).rev() {
        for j in (0..b.len()).rev() {
            if a[i] == b[j] {
                longest[i][j] = longest[i + 1][j + 1] + 1;
            } else {
                longest[i][j] = longest[i + 1][j].max(longest[i][j + 1]);
            }
        }
    }
    longest[0][0]
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Matched: an identical subtree");
    t.legend("visited", "Matched: same kind, enough children in common");
    t.legend("path", "Update: same node, new name");
    t.legend("frontier", "Move: same node, new place");
    t.legend("target", "Inserted or deleted");
    let old = Tree::new(&input["old"]);
    let fresh = Tree::new(&input["new"]);
    let mut old_nodes = t.nodes("old tree", "tree");
    let old_picture = draw(&old, &mut old_nodes);
    let mut new_nodes = t.nodes("new tree", "tree");
    let new_picture = draw(&fresh, &mut new_nodes);
    let mut script = t.table("edit script", NO_LABELS, &["step"]);
    let edits = Diff {
        old: &old,
        new: &fresh,
        old_nodes: &old_nodes,
        new_nodes: &new_nodes,
        old_picture,
        new_picture,
        script: &mut script,
        to_new: vec![-1; at(old.size())],
        to_old: vec![-1; at(fresh.size())],
        edits: Vec::new(),
    }
    .run();
    let old_lines = input["old_lines"].as_string_vec();
    let new_lines = input["new_lines"].as_string_vec();
    let kept = common_lines(&old_lines, &new_lines);
    let removed = old_lines.len() as i64 - kept;
    let added = new_lines.len() as i64 - kept;
    let count = edits.len() as i64;
    t.set("tree diff: edits", count);
    t.set("line diff: lines removed", removed);
    t.set("line diff: lines added", added);
    let only_whole = edits.iter().all(|e| e.what == "insert" || e.what == "delete");
    if edits.is_empty() {
        t.note("The trees are the same: nothing to do");
    } else if only_whole && count == old.size() + fresh.size() {
        t.note(format!(
            "Nothing could be matched: the tree diff deletes all {} old nodes and inserts all {} new ones, and says no \
             more than the line diff does",
            old.size(),
            fresh.size()
        ));
    } else {
        t.note(format!(
            "The tree diff is {count} edit{}. A line diff of the same change removes {removed} line{} and adds {added}",
            if count != 1 { "s" } else { "" },
            if removed != 1 { "s" } else { "" }
        ));
    }
}
