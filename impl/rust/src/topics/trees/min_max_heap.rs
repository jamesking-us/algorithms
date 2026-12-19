//! A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.

use algoviz::prelude::*;

/// Whether items[i] is on a min level: the root's level, then every second level below it.
fn is_min_level(mut i: i64) -> bool {
    let mut level = 0;
    while i > 0 {
        i = (i - 1) / 2;
        level += 1;
    }
    level % 2 == 0
}

/// A min-max heap of integers with a fixed capacity, stored as a binary heap is.
///
/// Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
/// on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
/// the root and the largest is one of the root's two children.
struct MinMaxHeap {
    t: Tracer,
    capacity: i64,
    size: i64,
    items: TracedArray,
}

impl MinMaxHeap {
    fn new(t: &Tracer, capacity: i64) -> MinMaxHeap {
        let items = t.array_with_layout("items", vec![0; capacity as usize], "heap");
        let heap = MinMaxHeap { t: t.clone(), capacity, size: 0, items };
        heap.items.range("heap", 0, -1);
        heap.t.set("size", 0);
        heap
    }

    /// Add a value in the next free slot and let it rise among the min or the max levels. Refused when full.
    fn insert(&mut self, value: i64) -> bool {
        if self.size == self.capacity {
            self.t.note("The heap is full: insert refused");
            return false;
        }
        let i = self.size;
        self.items.set(i, value);
        self.size += 1;
        self.items.range("heap", 0, self.size - 1);
        self.t.set("size", self.size);
        self.push_up(i);
        true
    }

    /// Remove and return the smallest value, the root; nothing if the heap is empty.
    fn delete_min(&mut self) -> Option<i64> {
        if self.size == 0 {
            self.t.note("The heap is empty: delete_min refused");
            return None;
        }
        self.t.note("The smallest value is the root");
        Some(self.remove_at(0, "min"))
    }

    /// Remove and return the largest value, the larger child of the root; nothing if the heap is empty.
    fn delete_max(&mut self) -> Option<i64> {
        if self.size == 0 {
            self.t.note("The heap is empty: delete_max refused");
            return None;
        }
        let mut at = 0;
        if self.size == 2 {
            at = 1;
        } else if self.size > 2 {
            at = if self.items.less(1, 2) { 2 } else { 1 };
        }
        self.t.note(if at > 0 {
            "The largest value is the larger child of the root"
        } else {
            "One value: it is the largest too"
        });
        Some(self.remove_at(at, "max"))
    }

    /// Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents.
    fn push_up(&mut self, i: i64) {
        if i == 0 {
            return;
        }
        let parent = (i - 1) / 2;
        if is_min_level(i) {
            if self.items.less(parent, i) {
                self.t.note("Larger than its parent, a max node: swap, then climb the max levels by grandparents");
                self.items.swap(i, parent);
                self.push_up_max(parent);
            } else {
                self.t.note("Not larger than its parent, a max node: climb the min levels by grandparents");
                self.push_up_min(i);
            }
        } else if self.items.less(i, parent) {
            self.t.note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents");
            self.items.swap(i, parent);
            self.push_up_min(parent);
        } else {
            self.t.note("Not smaller than its parent, a min node: climb the max levels by grandparents");
            self.push_up_max(i);
        }
    }

    /// Rise two levels at a time while smaller than the grandparent.
    fn push_up_min(&mut self, mut i: i64) {
        while i > 2 {
            let grandparent = ((i - 1) / 2 - 1) / 2;
            if !self.items.less(i, grandparent) {
                break;
            }
            self.items.swap(i, grandparent);
            i = grandparent;
        }
    }

    /// Rise two levels at a time while larger than the grandparent.
    fn push_up_max(&mut self, mut i: i64) {
        while i > 2 {
            let grandparent = ((i - 1) / 2 - 1) / 2;
            if !self.items.less(grandparent, i) {
                break;
            }
            self.items.swap(i, grandparent);
            i = grandparent;
        }
    }

    /// Take items[at] out: the last leaf takes its place and sinks.
    fn remove_at(&mut self, at: i64, which: &str) -> i64 {
        self.items.mark(at, "target");
        let removed = self.items.get(at);
        self.t.set(which, removed);
        let last = self.size - 1;
        if at != last {
            self.items.swap(at, last); // the last leaf takes the removed value's place
        }
        self.size -= 1;
        self.items.range("heap", 0, self.size - 1);
        self.items.set(last, 0);
        self.items.mark(at, "idle");
        self.t.set("size", self.size);
        if at < self.size {
            self.push_down(at);
        }
        removed
    }

    fn push_down(&mut self, i: i64) {
        if is_min_level(i) {
            self.push_down_min(i);
        } else {
            self.push_down_max(i);
        }
    }

    /// Sink on the min levels: swap with the smallest child or grandchild while it is smaller.
    fn push_down_min(&mut self, mut i: i64) {
        while 2 * i + 1 < self.size {
            let m = self.extreme_below(i, true);
            if m > 2 * i + 2 {
                // a grandchild
                if !self.items.less(m, i) {
                    break;
                }
                self.items.swap(m, i);
                let parent = (m - 1) / 2;
                if self.items.less(parent, m) {
                    // it may now be larger than the max level between them
                    self.items.swap(m, parent);
                }
                i = m;
            } else {
                // a child, on a max level: the value has no grandchildren to pass
                if self.items.less(m, i) {
                    self.items.swap(m, i);
                }
                break;
            }
        }
    }

    /// Sink on the max levels: swap with the largest child or grandchild while it is larger.
    fn push_down_max(&mut self, mut i: i64) {
        while 2 * i + 1 < self.size {
            let m = self.extreme_below(i, false);
            if m > 2 * i + 2 {
                // a grandchild
                if !self.items.less(i, m) {
                    break;
                }
                self.items.swap(m, i);
                let parent = (m - 1) / 2;
                if self.items.less(m, parent) {
                    // it may now be smaller than the min level between them
                    self.items.swap(m, parent);
                }
                i = m;
            } else {
                // a child, on a min level
                if self.items.less(i, m) {
                    self.items.swap(m, i);
                }
                break;
            }
        }
    }

    /// The index of the smallest (or largest) of the children and grandchildren of items[i].
    fn extreme_below(&self, i: i64, smallest: bool) -> i64 {
        let first_child = 2 * i + 1;
        let candidates =
            [first_child + 1, 2 * first_child + 1, 2 * first_child + 2, 2 * first_child + 3, 2 * first_child + 4];
        let mut best = first_child;
        for c in candidates {
            if c >= self.size {
                break;
            }
            if if smallest { self.items.less(c, best) } else { self.items.less(best, c) } {
                best = c;
            }
        }
        best
    }
}

fn apply(heap: &mut MinMaxHeap, operation: &Json) {
    match operation[0].as_str() {
        "insert" => {
            heap.insert(operation[1].as_i64());
        }
        "delete_min" => {
            heap.delete_min();
        }
        "delete_max" => {
            heap.delete_max();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut heap = MinMaxHeap::new(t, input["capacity"].as_i64());
    for operation in input["operations"].as_array() {
        apply(&mut heap, operation);
    }
}
