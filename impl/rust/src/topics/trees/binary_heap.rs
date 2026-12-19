//! A binary min-heap: a complete binary tree in an array, with the smallest value at the root.

use algoviz::prelude::*;

/// A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2].
struct BinaryHeap {
    t: Tracer,
    capacity: i64,
    size: i64,
    items: TracedArray,
}

impl BinaryHeap {
    /// Start with the given values, in any order, and arrange them as a heap.
    fn new(t: &Tracer, capacity: i64, values: Vec<i64>) -> BinaryHeap {
        let size = values.len() as i64;
        let items = t.array_with_layout("items", padded(values, capacity), "heap");
        let mut heap = BinaryHeap { t: t.clone(), capacity, size, items };
        heap.items.range("heap", 0, heap.size - 1);
        heap.t.set("size", heap.size);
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
        self.size += 1;
        self.items.range("heap", 0, self.size - 1);
        self.t.set("size", self.size);
        self.sift_up(self.size - 1);
        true
    }

    /// The smallest value, which stays in the heap, or nothing if the heap is empty.
    fn peek(&mut self) -> Option<i64> {
        if self.size == 0 {
            self.t.note("The heap is empty: nothing to peek at");
            return None;
        }
        Some(self.items.get(0))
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
            self.items.swap(0, last); // the last leaf takes the root's place
        }
        self.size -= 1;
        self.items.range("heap", 0, self.size - 1);
        self.items.set(last, 0);
        self.t.set("size", self.size);
        self.sift_down(0);
        Some(smallest)
    }

    /// Floyd's construction: sift down every parent, from the last one back to the root.
    fn heapify(&mut self) {
        self.t.note("Heapify: sift down every parent, from the last one back to the root");
        let mut i = self.size / 2 - 1;
        while i >= 0 {
            self.sift_down(i);
            i -= 1;
        }
    }

    /// Let items[i] rise while it is smaller than its parent, items[(i-1)/2].
    fn sift_up(&mut self, mut i: i64) {
        while i > 0 {
            let parent = (i - 1) / 2;
            if !self.items.less(i, parent) {
                break;
            }
            self.items.swap(i, parent);
            i = parent;
        }
    }

    /// Let items[i] sink until neither child is smaller.
    fn sift_down(&mut self, mut i: i64) {
        while 2 * i + 1 < self.size {
            let mut child = 2 * i + 1;
            if child + 1 < self.size && self.items.less(child + 1, child) {
                child += 1; // the smaller of the two children
            }
            if !self.items.less(child, i) {
                break;
            }
            self.items.swap(i, child);
            i = child;
        }
    }
}

/// The values followed by zeros, one slot for each unit of capacity.
fn padded(mut values: Vec<i64>, capacity: i64) -> Vec<i64> {
    values.resize(capacity as usize, 0);
    values
}

fn apply(heap: &mut BinaryHeap, operation: &Json) {
    match operation[0].as_str() {
        "insert" => {
            heap.insert(operation[1].as_i64());
        }
        "extract_min" => {
            heap.extract_min();
        }
        "peek" => {
            heap.peek();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut heap = BinaryHeap::new(t, input["capacity"].as_i64(), input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut heap, operation);
    }
}
