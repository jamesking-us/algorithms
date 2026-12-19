//! An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.

use algoviz::prelude::*;

type Rect = [i64; 4]; // x_lo, y_lo, x_hi, y_hi

fn area(r: &Rect) -> i64 {
    (r[2] - r[0]) * (r[3] - r[1])
}

fn join(a: &Rect, b: &Rect) -> Rect {
    [a[0].min(b[0]), a[1].min(b[1]), a[2].max(b[2]), a[3].max(b[3])]
}

/// How much the box's area grows if it has to cover r as well.
fn enlargement(bounds: &Rect, r: &Rect) -> i64 {
    area(&join(bounds, r)) - area(bounds)
}

/// Whether two rectangles share a point; touching edges count.
fn overlaps(a: &Rect, b: &Rect) -> bool {
    a[0] <= b[2] && b[0] <= a[2] && a[1] <= b[3] && b[1] <= a[3]
}

fn corners(r: &Rect) -> Vec<(f64, f64)> {
    let [x_lo, y_lo, x_hi, y_hi] = r.map(|c| c as f64);
    vec![(x_lo, y_lo), (x_hi, y_lo), (x_hi, y_hi), (x_lo, y_hi)]
}

fn rect_name(i: usize) -> String {
    format!("R{}", i + 1)
}

/// A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above.
struct Group {
    number: usize,
    name: String,
    leaf: bool,
    node: Node,          // how the node is drawn in the tree
    entries: Vec<usize>, // rectangle numbers in a leaf, node numbers above
    parent: Option<usize>,
    mbr: Rect, // the bounding box of the entries
}

/// Guttman's R-tree with the quadratic split.
///
/// A node holds at most `capacity` entries and, unless it is the root, at least
/// `capacity / 2`. A new rectangle goes down to the leaf whose box grows least to take it.
/// A node that overflows is split in two, and the split may climb to the root, which is how
/// the tree grows taller: from the top, so that every leaf stays at the same depth.
struct RTree {
    t: Tracer,
    plane: TracedPlane,
    capacity: usize,
    minimum: usize,
    tree: TracedNodes,
    rects: Vec<Rect>,
    items: Vec<Node>,   // each rectangle's box in the tree
    points: Vec<usize>, // each rectangle's label in the plane
    groups: Vec<Group>,
    root: usize,
    marked: Vec<Node>,   // boxes the last operation marked
    found: Vec<usize>,   // rectangles the last search found
    skipped: Vec<usize>, // nodes the last search skipped
}

impl RTree {
    fn new(t: &Tracer, plane: TracedPlane, capacity: usize) -> RTree {
        let mut tree = RTree {
            t: t.clone(),
            plane,
            capacity,
            minimum: capacity / 2,
            tree: t.nodes("tree", "tree"),
            rects: Vec::new(),
            items: Vec::new(),
            points: Vec::new(),
            groups: Vec::new(),
            root: 0,
            marked: Vec::new(),
            found: Vec::new(),
            skipped: Vec::new(),
        };
        tree.root = tree.new_group(true);
        tree.tree.pointer("root", tree.groups[tree.root].node);
        t.legend("frontier", "Node box");
        tree
    }

    fn insert(&mut self, r: Rect) {
        self.clear_marks();
        let i = self.rects.len();
        self.rects.push(r);
        self.plane.path(&rect_name(i), &corners(&r), true, None);
        let point =
            self.plane.add_with((r[0] + r[2]) as f64 / 2.0, (r[1] + r[3]) as f64 / 2.0, rect_name(i).as_str(), "dot");
        self.points.push(point);
        let item = self.tree.create_labelled(i, &rect_name(i));
        self.items.push(item);
        let leaf = self.choose_leaf(&r);
        self.groups[leaf].entries.push(i);
        self.show(leaf);
        let sibling = if self.groups[leaf].entries.len() > self.capacity { Some(self.split(leaf)) } else { None };
        self.adjust(leaf, sibling);
    }

    /// Every rectangle that meets q: only nodes whose box meets q are opened.
    fn search(&mut self, q: &Rect) -> Vec<usize> {
        self.clear_marks();
        self.t.note("Search: open only the nodes whose box meets the query");
        self.plane.path("query", &corners(q), true, "target");
        let mut found = Vec::new();
        self.mark(self.groups[self.root].node, "active");
        self.search_in(self.root, q, &mut found);
        self.found = found.clone();
        self.t.set("found", found.len());
        found
    }

    fn new_group(&mut self, leaf: bool) -> usize {
        let number = self.groups.len();
        let name = format!("N{}", number + 1);
        let node = self.tree.create_labelled(number, &name);
        self.groups.push(Group { number, name, leaf, node, entries: Vec::new(), parent: None, mbr: [0, 0, 0, 0] });
        number
    }

    fn entry_rect(&self, group: usize, entry: usize) -> Rect {
        if self.groups[group].leaf { self.rects[entry] } else { self.groups[entry].mbr }
    }

    fn entry_box(&self, group: usize, entry: usize) -> Node {
        if self.groups[group].leaf { self.items[entry] } else { self.groups[entry].node }
    }

    fn entry_name(&self, group: usize, entry: usize) -> String {
        if self.groups[group].leaf { rect_name(entry) } else { self.groups[entry].name.clone() }
    }

    /// From the root down, take the child whose box grows least; on a tie the smaller box, then the first.
    fn choose_leaf(&mut self, r: &Rect) -> usize {
        let mut group = self.root;
        self.mark(self.groups[group].node, "active");
        while !self.groups[group].leaf {
            let mut best: Option<usize> = None;
            let mut best_growth = 0;
            let mut best_area = 0;
            let mut growths = String::new();
            for &child in &self.groups[group].entries {
                let mbr = &self.groups[child].mbr;
                let growth = enlargement(mbr, r);
                growths +=
                    &format!("{}{} +{growth}", if growths.is_empty() { "" } else { ", " }, self.groups[child].name);
                if best.is_none() || growth < best_growth || (growth == best_growth && area(mbr) < best_area) {
                    best = Some(child);
                    best_growth = growth;
                    best_area = area(mbr);
                }
            }
            self.t.note(format!("Choose a child of {} by growth in area: {growths}", self.groups[group].name));
            group = best.unwrap();
            self.mark(self.groups[group].node, "active");
        }
        group
    }

    /// Quadratic split: the two entries that would waste the most space together start two groups.
    fn split(&mut self, group: usize) -> usize {
        let entries = self.groups[group].entries.clone();
        let count = entries.len();
        let mut seeds: Option<(usize, usize)> = None;
        let mut worst = 0;
        for a in 0..count {
            for b in a + 1..count {
                let ra = self.entry_rect(group, entries[a]);
                let rb = self.entry_rect(group, entries[b]);
                let waste = area(&join(&ra, &rb)) - area(&ra) - area(&rb);
                if seeds.is_none() || waste > worst {
                    seeds = Some((a, b));
                    worst = waste;
                }
            }
        }
        let (seed_a, seed_b) = seeds.unwrap();
        self.t.note(format!(
            "{} has {count} entries, one too many: split it. {} and {} would waste the most area in one box ({worst}): they start the two groups",
            self.groups[group].name,
            self.entry_name(group, entries[seed_a]),
            self.entry_name(group, entries[seed_b])
        ));
        let mut group_a = vec![entries[seed_a]];
        let mut group_b = vec![entries[seed_b]];
        let mut box_a = self.entry_rect(group, entries[seed_a]);
        let mut box_b = self.entry_rect(group, entries[seed_b]);
        let mut rest: Vec<usize> = Vec::new();
        for (k, &entry) in entries.iter().enumerate() {
            if k != seed_a && k != seed_b {
                rest.push(entry);
            }
        }
        while !rest.is_empty() {
            // A group that needs every remaining entry to reach the minimum takes them all.
            if group_a.len() + rest.len() == self.minimum {
                for &e in &rest {
                    group_a.push(e);
                    box_a = join(&box_a, &self.entry_rect(group, e));
                }
                break;
            }
            if group_b.len() + rest.len() == self.minimum {
                for &e in &rest {
                    group_b.push(e);
                    box_b = join(&box_b, &self.entry_rect(group, e));
                }
                break;
            }
            // Next, the entry that cares most which group it joins.
            let mut pick = 0;
            let mut best_gap = -1;
            for (k, &entry) in rest.iter().enumerate() {
                let r = self.entry_rect(group, entry);
                let gap = (enlargement(&box_a, &r) - enlargement(&box_b, &r)).abs();
                if gap > best_gap {
                    pick = k;
                    best_gap = gap;
                }
            }
            let e = rest.remove(pick);
            let r = self.entry_rect(group, e);
            let grow_a = enlargement(&box_a, &r);
            let grow_b = enlargement(&box_b, &r);
            let to_a = if grow_a != grow_b {
                grow_a < grow_b // the group whose box grows less
            } else if area(&box_a) != area(&box_b) {
                area(&box_a) < area(&box_b) // then the smaller box
            } else {
                group_a.len() <= group_b.len() // then the smaller group
            };
            if to_a {
                group_a.push(e);
                box_a = join(&box_a, &r);
            } else {
                group_b.push(e);
                box_b = join(&box_b, &r);
            }
        }
        let sibling = self.new_group(self.groups[group].leaf);
        self.groups[group].entries = group_a;
        self.groups[sibling].entries = group_b;
        self.show(group);
        self.show(sibling);
        sibling
    }

    /// Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split.
    fn adjust(&mut self, mut group: usize, mut sibling: Option<usize>) {
        while group != self.root {
            let parent = self.groups[group].parent.unwrap();
            if let Some(sibling) = sibling {
                let number = self.groups[sibling].number;
                self.groups[parent].entries.push(number);
            }
            self.show(parent);
            sibling = if self.groups[parent].entries.len() > self.capacity { Some(self.split(parent)) } else { None };
            group = parent;
        }
        if let Some(sibling) = sibling {
            // The root split: a new root above the two halves makes the tree one level taller.
            self.t.note("The root split: a new root holds the two halves, and every leaf is one level deeper");
            let root = self.new_group(false);
            self.groups[root].entries = vec![self.groups[group].number, self.groups[sibling].number];
            self.root = root;
            self.show(root);
            self.tree.pointer("root", self.groups[root].node);
        }
    }

    /// Recompute a node's box from its entries and redraw it, in the plane and in the tree.
    fn show(&mut self, group: usize) {
        let entries = self.groups[group].entries.clone();
        let mut bounds = self.entry_rect(group, entries[0]);
        for &entry in &entries[1..] {
            bounds = join(&bounds, &self.entry_rect(group, entry));
        }
        self.groups[group].mbr = bounds;
        if !self.groups[group].leaf {
            for &e in &entries {
                self.groups[e].parent = Some(group);
            }
        }
        self.plane.path(&self.groups[group].name, &corners(&bounds), true, "frontier");
        let children: Vec<Node> = entries.iter().map(|&e| self.entry_box(group, e)).collect();
        self.tree.set_children(self.groups[group].node, children);
    }

    fn search_in(&mut self, group: usize, q: &Rect, found: &mut Vec<usize>) {
        let entries = self.groups[group].entries.clone();
        let leaf = self.groups[group].leaf;
        for e in entries {
            let r = self.entry_rect(group, e);
            if !overlaps(&r, q) {
                self.mark(self.entry_box(group, e), "rejected"); // nothing inside this box can meet q
                if leaf {
                    self.plane.mark(self.points[e], "rejected");
                } else {
                    self.skipped.push(e);
                    self.plane.path(&self.groups[e].name, &corners(&r), true, "rejected");
                }
            } else if leaf {
                self.mark(self.items[e], "path");
                self.plane.mark(self.points[e], "path");
                self.plane.path(&rect_name(e), &corners(&r), true, "path");
                found.push(e);
            } else {
                self.mark(self.groups[e].node, "active");
                self.search_in(e, q, found);
            }
        }
    }

    fn mark(&mut self, node: Node, state: &str) {
        self.tree.mark(node, state);
        self.marked.push(node);
    }

    /// Undo what the last operation marked, in the tree and in the plane.
    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.tree.mark(node, "idle");
        }
        self.marked.clear();
        if !self.found.is_empty() || !self.skipped.is_empty() {
            self.plane.mark_all(&self.points, "idle");
        }
        for &e in &self.found {
            self.plane.path(&rect_name(e), &corners(&self.rects[e]), true, None);
        }
        for &group in &self.skipped {
            self.plane.path(&self.groups[group].name, &corners(&self.groups[group].mbr), true, "frontier");
        }
        self.found.clear();
        self.skipped.clear();
    }
}

fn rect(r: &Json) -> Rect {
    [r[0].as_i64(), r[1].as_i64(), r[2].as_i64(), r[3].as_i64()]
}

pub fn run(input: &Json, t: &Tracer) {
    let plane = t.plane("plane", &input["plane"]);
    let mut tree = RTree::new(t, plane, input["capacity"].as_usize());
    for r in input["rectangles"].as_array() {
        tree.insert(rect(r));
    }
    for q in input["searches"].as_array() {
        tree.search(&rect(q));
    }
}
