//! A d-ary min-heap: a complete tree in an array in which every node has up to d children.

use algoviz::prelude::*;

/// A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].
///
/// The array is the heap. The tree below it draws the same values in the same places, so
/// that the shape is visible: node i of the tree always shows items[i].
struct DAryHeap {
    t: Tracer,
    d: i64,
    capacity: i64,
    size: i64,
    items: TracedArray,
    tree: TracedNodes,
    shown: Vec<Node>,
}

impl DAryHeap {
    /// Start with the given values, in any order, and arrange them as a heap.
    fn new(t: &Tracer, d: i64, capacity: i64, values: Vec<i64>) -> DAryHeap {
        let size = values.len() as i64;
        let items = t.array("items", padded(values, capacity));
        let tree = t.nodes("tree", "tree");
        let mut heap = DAryHeap { t: t.clone(), d, capacity, size, items, tree, shown: Vec::new() };
        heap.items.extent(heap.size, heap.capacity);
        heap.items.range("heap", 0, heap.size - 1);
        for i in 0..heap.size {
            heap.grow(i);
        }
        heap.show_size();
        if heap.size > 1 {
            heap.heapify();
        }
        heap
    }

    /// Add a value in the next free slot and let it rise. Refused when the heap is full.
    fn insert(&mut self, value: i64) -> bool {
        if self.size == self.capacity {
            self.t.note("The heap is full: insert refused");
            return false;
        }
        self.items.set(self.size, value);
        self.grow(self.size);
        self.size += 1;
        self.items.range("heap", 0, self.size - 1);
        self.show_size();
        self.sift_up(self.size - 1);
        true
    }

    /// Remove and return the smallest value, or nothing if the heap is empty.
    fn extract_min(&mut self) -> Option<i64> {
        if self.size == 0 {
            self.t.note("The heap is empty: extract_min refused");
            return None;
        }
        let smallest = self.items.get(0);
        self.t.set("extracted", smallest);
        let last = self.size - 1;
        if last > 0 {
            self.exchange(0, last); // the last leaf takes the root's place
        }
        self.size -= 1;
        self.items.extent(self.size, self.capacity);
        self.items.range("heap", 0, self.size - 1);
        self.shrink(last);
        self.show_size();
        self.sift_down(0);
        Some(smallest)
    }

    fn parent(&self, i: i64) -> i64 {
        (i - 1) / self.d
    }

    fn first_child(&self, i: i64) -> i64 {
        self.d * i + 1
    }

    /// Floyd's construction: sift down every parent, from the last one back to the root.
    fn heapify(&mut self) {
        self.t.note("Heapify: sift down every parent, from the last one back to the root");
        let mut i = self.parent(self.size - 1);
        while i >= 0 {
            self.sift_down(i);
            i -= 1;
        }
    }

    /// Let items[i] rise while it is smaller than its parent.
    fn sift_up(&mut self, mut i: i64) {
        while i > 0 {
            let above = self.parent(i);
            if !self.items.less(i, above) {
                break;
            }
            self.exchange(i, above);
            i = above;
        }
    }

    /// Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons.
    fn sift_down(&mut self, mut i: i64) {
        while self.first_child(i) < self.size {
            let first = self.first_child(i);
            let last = (first + self.d).min(self.size) - 1;
            self.items.range("children", first, last);
            let mut best = first;
            for child in first + 1..=last {
                if self.items.less(child, best) {
                    best = child;
                }
            }
            if !self.items.less(best, i) {
                break;
            }
            self.exchange(i, best);
            i = best;
        }
        self.items.range("children", 1, 0);
    }

    /// Swap two slots of the array, and the two values the tree shows for them.
    fn exchange(&mut self, i: i64, j: i64) {
        self.items.swap(i, j);
        self.tree.set_value(self.shown[i as usize], self.items.peek(i));
        self.tree.set_value(self.shown[j as usize], self.items.peek(j));
    }

    /// Draw slot i in the tree, as the last child of its parent.
    fn grow(&mut self, i: i64) {
        let node = self.tree.create(self.items.peek(i));
        self.tree.note(node, format!("[{i}]"));
        self.shown.push(node);
        if i > 0 {
            let above = self.shown[self.parent(i) as usize];
            let mut children = self.tree.children(above).to_vec();
            children.push(node);
            self.tree.set_children(above, children);
        }
    }

    /// Take slot i, the last one, out of the tree.
    fn shrink(&mut self, i: i64) {
        let node = self.shown.pop().unwrap();
        if i > 0 {
            let above = self.shown[self.parent(i) as usize];
            let mut children = self.tree.children(above).to_vec();
            children.pop();
            self.tree.set_children(above, children);
        }
        self.tree.free(node);
    }

    /// The size, and the number of levels the tree needs for it.
    fn show_size(&self) {
        self.t.set("size", self.size);
        let mut levels = 0;
        let mut full = 0; // how many slots the first `levels` levels hold
        let mut width = 1;
        while full < self.size {
            full += width;
            width *= self.d;
            levels += 1;
        }
        self.t.set("levels", levels);
    }
}

/// The values followed by zeros, one slot for each unit of capacity.
fn padded(mut values: Vec<i64>, capacity: i64) -> Vec<i64> {
    values.resize(capacity as usize, 0);
    values
}

pub fn run(input: &Json, t: &Tracer) {
    let d = input["d"].as_i64();
    t.set("d", d);
    let mut heap = DAryHeap::new(t, d, input["capacity"].as_i64(), input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => {
                heap.insert(operation[1].as_i64());
            }
            "extract_min" => {
                heap.extract_min();
            }
            _ => {}
        }
    }
}
