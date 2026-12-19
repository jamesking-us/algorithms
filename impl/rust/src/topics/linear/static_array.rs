//! A static array: a block of slots of fixed capacity, of which the first `size` hold values.

use algoviz::prelude::*;

/// The values followed by zeros, one entry per slot.
fn padded(mut values: Vec<i64>, capacity: usize) -> Vec<i64> {
    values.resize(capacity, 0);
    values
}

struct StaticArray {
    t: Tracer,
    items: TracedArray,
    size: i64,
}

impl StaticArray {
    fn new(t: &Tracer, capacity: usize, values: Vec<i64>) -> StaticArray {
        let size = values.len() as i64;
        let items = t.array("items", padded(values, capacity));
        items.range("in use", 0, size - 1);
        t.set("size", size);
        StaticArray { t: t.clone(), items, size }
    }

    /// Return the value at an index, or nothing if no value is there. One step, wherever it is.
    fn get(&self, index: i64) -> Option<i64> {
        if index < 0 || index >= self.size {
            self.t.note(format!("Index {index} is out of range: get refused"));
            return None;
        }
        Some(self.items.get(index))
    }

    /// Insert a value at an index. Every value from there on moves one slot right.
    fn insert(&mut self, index: i64, value: i64) -> bool {
        if self.size == self.items.size() as i64 {
            self.t.note("The array is full: insert refused");
            return false;
        }
        if index < 0 || index > self.size {
            self.t.note(format!("Index {index} is out of range: insert refused"));
            return false;
        }
        self.items.pointer("index", index);
        let mut i = self.size;
        while i > index {
            // from the right, so nothing is overwritten
            let moved = self.items.get(i - 1);
            self.items.set(i, moved);
            i -= 1;
        }
        self.items.set(index, value);
        self.size += 1;
        self.items.range("in use", 0, self.size - 1);
        self.t.set("size", self.size);
        self.items.pointer("index", -1);
        true
    }

    /// Remove the value at an index and return it. Every value after it moves one slot left.
    fn remove(&mut self, index: i64) -> Option<i64> {
        if index < 0 || index >= self.size {
            self.t.note(format!("Index {index} is out of range: remove refused"));
            return None;
        }
        self.items.pointer("index", index);
        let removed = self.items.get(index);
        for i in index..self.size - 1 {
            let moved = self.items.get(i + 1);
            self.items.set(i, moved);
        }
        self.size -= 1; // the last slot keeps its old value, but it is no longer in use
        self.items.range("in use", 0, self.size - 1);
        self.t.set("size", self.size);
        self.items.pointer("index", -1);
        Some(removed)
    }
}

fn apply(array: &mut StaticArray, operation: &Json) {
    match operation[0].as_str() {
        "get" => {
            array.get(operation[1].as_i64());
        }
        "insert" => {
            array.insert(operation[1].as_i64(), operation[2].as_i64());
        }
        "remove" => {
            array.remove(operation[1].as_i64());
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut array = StaticArray::new(t, input["capacity"].as_usize(), input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut array, operation);
    }
}
