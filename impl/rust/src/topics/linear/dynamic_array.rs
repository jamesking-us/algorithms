//! Dynamic array: an array that grows by moving into a larger block when its block is full.

use algoviz::prelude::*;

/// Values in one contiguous block of memory, with spare slots at the end for values still to come.
struct DynamicArray {
    t: Tracer,
    blocks: Vec<TracedArray>,
    current: usize,
    size: usize,
    capacity: usize,
    factor: usize,
    add: usize,
    shrink_at: usize,
    copies: usize,
}

impl DynamicArray {
    /// `factor` multiplies the capacity when the block is full; 0 adds `add` slots instead.
    /// `shrink_at` halves the block when only one slot in that many is used; 0 never shrinks.
    fn new(t: &Tracer, capacity: usize, factor: usize, add: usize, shrink_at: usize, largest: usize) -> DynamicArray {
        // Two regions of memory. The values live in one of them; a move copies them to the other.
        let blocks = vec![t.array("block A", vec![0; largest]), t.array("block B", vec![0; largest])];
        blocks[0].extent(0, capacity);
        blocks[1].extent(0, 0);
        DynamicArray { t: t.clone(), blocks, current: 0, size: 0, capacity, factor, add, shrink_at, copies: 0 }
    }

    /// Add a value at the end. Usually one write; now and then a move first.
    fn append(&mut self, value: i64) {
        if self.size == self.capacity {
            self.t.note(format!("The block is full: {} of {} slots", self.size, self.capacity));
            let capacity = if self.factor > 0 { self.capacity * self.factor } else { self.capacity + self.add };
            self.move_to(capacity);
        }
        self.blocks[self.current].set(self.size, value);
        self.size += 1;
        self.t.set("size", self.size);
    }

    /// Remove and return the last value.
    fn pop(&mut self) -> i64 {
        let block = &self.blocks[self.current];
        self.size -= 1;
        let value = block.get(self.size);
        block.extent(self.size, self.capacity);
        self.t.set("size", self.size);
        if self.shrink_at > 0 && self.capacity > 1 && self.size * self.shrink_at <= self.capacity {
            self.t.note(format!("Only {} of {} slots are used: move to a smaller block", self.size, self.capacity));
            self.move_to(self.capacity / 2);
        }
        value
    }

    /// The value at position `i`: one read, wherever `i` is.
    fn get(&self, i: usize) -> i64 {
        self.blocks[self.current].get(i)
    }

    fn size(&self) -> usize {
        self.size
    }

    /// Allocate a block with the new capacity, copy every value across, and free the old block.
    fn move_to(&mut self, capacity: usize) {
        let (old_block, new_block) = (self.current, 1 - self.current);
        self.blocks[new_block].extent(0, capacity);
        for i in 0..self.size {
            let value = self.blocks[old_block].get(i);
            self.blocks[new_block].set(i, value);
        }
        self.copies += self.size;
        self.blocks[old_block].extent(0, 0);
        self.current = 1 - self.current;
        self.capacity = capacity;
        self.t.set("capacity", capacity);
        self.t.set("copies", self.copies);
    }
}

/// The largest block the operations will need, found by counting without storing anything.
fn largest_capacity(operations: &Json, mut capacity: usize, factor: usize, add: usize, shrink_at: usize) -> usize {
    let mut size = 0;
    let mut largest = capacity;
    for operation in operations.as_array() {
        let name = operation[0].as_str();
        if name == "append" {
            if size == capacity {
                capacity = if factor > 0 { capacity * factor } else { capacity + add };
                largest = largest.max(capacity);
            }
            size += 1;
        } else if name == "pop" && size > 0 {
            size -= 1;
            if shrink_at > 0 && capacity > 1 && size * shrink_at <= capacity {
                capacity /= 2;
            }
        }
    }
    largest
}

pub fn run(input: &Json, t: &Tracer) {
    let capacity = input["capacity"].as_usize();
    let factor = input["factor"].as_usize();
    let add = input["add"].as_usize();
    let shrink_at = input["shrink_at"].as_usize();
    let largest = largest_capacity(&input["operations"], capacity, factor, add, shrink_at);
    let mut items = DynamicArray::new(t, capacity, factor, add, shrink_at, largest);
    t.set("size", 0);
    t.set("capacity", capacity);
    t.set("copies", 0);
    for operation in input["operations"].as_array() {
        let name = operation[0].as_str();
        if name == "append" {
            items.append(operation[1].as_i64());
        } else if name == "pop" {
            if items.size() > 0 {
                items.pop();
            }
        } else {
            let i = operation[1].as_i64();
            if i < items.size() as i64 {
                items.get(i as usize);
            }
        }
    }
}
