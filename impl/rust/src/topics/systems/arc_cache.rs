//! Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
//! and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
//! from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
//! moves the target size p of T1 towards that side.

use algoviz::prelude::*;

#[derive(PartialEq)]
enum Outcome {
    Hit,
    Ghost,
    Miss,
}

/// One of ARC's four lists, least recently used first, drawn as a linked list.
struct PageList {
    nodes: TracedNodes,
    label: Node,
    items: Vec<Node>,
}

impl PageList {
    fn new(t: &Tracer, name: &str) -> PageList {
        let mut nodes = t.nodes(name, "list");
        // The first node only carries the list's name; the pages hang off it.
        let label = nodes.create_labelled(0, name);
        nodes.pointer("head", label);
        PageList { nodes, label, items: Vec::new() }
    }

    fn size(&self) -> i64 {
        self.items.len() as i64
    }

    /// Where the page is in the list, or None. A cache finds it with a hash table, so this is not traced.
    fn find(&self, page: i64) -> Option<usize> {
        self.items.iter().position(|&node| self.nodes.peek(node) == page)
    }

    /// Add a page at the most recently used end.
    fn push(&mut self, page: i64) {
        let node = self.nodes.create(page);
        let last = *self.items.last().unwrap_or(&self.label);
        self.nodes.set_next(last, node);
        self.items.push(node);
    }

    /// Take out the page at position i (0 is the least recently used) and return it.
    fn remove(&mut self, i: usize) -> i64 {
        let node = self.items.remove(i);
        let page = self.nodes.peek(node);
        let before = if i > 0 { self.items[i - 1] } else { self.label };
        let after = self.nodes.next(node);
        self.nodes.set_next(before, after);
        self.nodes.free(node);
        page
    }
}

struct Arc<'a> {
    t: &'a Tracer,
    c: i64,
    p: i64, // the target size of T1
    t1: PageList,
    t2: PageList,
    b1: PageList,
    b2: PageList,
}

impl<'a> Arc<'a> {
    fn new(t: &'a Tracer, capacity: i64) -> Arc<'a> {
        let cache = Arc {
            t,
            c: capacity,
            p: 0,
            t1: PageList::new(t, "T1"),
            t2: PageList::new(t, "T2"),
            b1: PageList::new(t, "B1"),
            b2: PageList::new(t, "B2"),
        };
        t.set("p", cache.p);
        cache
    }

    fn t1_size(&self) -> i64 {
        self.t1.size()
    }

    /// Serve one reference. Return Hit, Ghost (a miss remembered by a ghost list) or Miss.
    fn request(&mut self, page: i64) -> Outcome {
        if let Some(i) = self.t1.find(page) {
            self.t1.remove(i); // seen twice now: it moves to T2
            self.t2.push(page);
            return Outcome::Hit;
        }
        if let Some(i) = self.t2.find(page) {
            self.t2.remove(i);
            self.t2.push(page);
            return Outcome::Hit;
        }

        if let Some(i) = self.b1.find(page) {
            // Evicted from T1 too soon: T1 should be bigger.
            let delta = if self.b1.size() >= self.b2.size() { 1 } else { self.b2.size() / self.b1.size() };
            self.p = self.c.min(self.p + delta);
            self.t.set("p", self.p);
            self.replace(false);
            self.b1.remove(i);
            self.t2.push(page);
            return Outcome::Ghost;
        }
        if let Some(i) = self.b2.find(page) {
            // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
            let delta = if self.b2.size() >= self.b1.size() { 1 } else { self.b1.size() / self.b2.size() };
            self.p = 0.max(self.p - delta);
            self.t.set("p", self.p);
            self.replace(true);
            self.b2.remove(i);
            self.t2.push(page);
            return Outcome::Ghost;
        }

        // A page not seen lately. Make room, and keep the ghost lists within their bounds.
        if self.t1.size() + self.b1.size() == self.c {
            if self.t1.size() < self.c {
                self.b1.remove(0);
                self.replace(false);
            } else {
                self.t1.remove(0); // B1 is empty and T1 fills the cache: its oldest page is forgotten
            }
        } else {
            let total = self.t1.size() + self.t2.size() + self.b1.size() + self.b2.size();
            if total >= self.c {
                if total == 2 * self.c {
                    self.b2.remove(0);
                }
                self.replace(false);
            }
        }
        self.t1.push(page);
        Outcome::Miss
    }

    /// Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
    /// is remembered at the recent end of the matching ghost list.
    fn replace(&mut self, in_b2: bool) {
        let size = self.t1.size();
        if size > 0 && (size > self.p || (in_b2 && size == self.p)) {
            let page = self.t1.remove(0);
            self.b1.push(page);
        } else {
            let page = self.t2.remove(0);
            self.b2.push(page);
        }
    }
}

/// One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit.
fn lru_step(recent: &mut Vec<i64>, page: i64, capacity: i64) -> bool {
    let found = recent.iter().position(|&p| p == page);
    let hit = found.is_some();
    if let Some(found) = found {
        recent.remove(found);
    } else if recent.len() as i64 == capacity {
        recent.remove(0);
    }
    recent.push(page);
    hit
}

/// Serve the references with ARC and with LRU, side by side. Return the hits of each.
fn compare(references: &[i64], capacity: i64, t: &Tracer) -> Vec<i64> {
    let columns: Vec<String> = references.iter().map(|page| page.to_string()).collect();
    let mut table = t.table("hits", &["ARC", "LRU"], &columns);
    let chart = t.plot("target", &["p", "T1 size"], "reference", "pages");
    let mut cache = Arc::new(t, capacity);
    let mut recent = Vec::new();
    let mut hits = vec![0i64, 0];
    for (now, &page) in references.iter().enumerate() {
        let outcome = cache.request(page);
        table.set(0, now, page);
        if outcome == Outcome::Hit {
            hits[0] += 1;
            t.set("ARC hits", hits[0]);
            table.mark(0, now, "target");
        } else {
            table.mark(0, now, if outcome == Outcome::Ghost { "pivot" } else { "frontier" });
        }
        table.set(1, now, page);
        if lru_step(&mut recent, page, capacity) {
            hits[1] += 1;
            t.set("LRU hits", hits[1]);
            table.mark(1, now, "target");
        } else {
            table.mark(1, now, "frontier");
        }
        chart.add("p", now, cache.p);
        chart.add("T1 size", now, cache.t1_size());
    }
    hits
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Hit");
    t.legend("frontier", "Miss");
    t.legend("pivot", "Ghost hit");
    compare(&input["references"].as_i64_vec(), input["capacity"].as_i64(), t);
}
