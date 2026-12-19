//! Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
//! takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
//! and splits off what it needs; a freed block is merged with free neighbours.

use std::collections::BTreeMap;

use algoviz::prelude::*;

struct FreeListAllocator {
    t: Tracer,
    fit: String,
    memory: TracedArray,
    blocks: TracedNodes,
    start: BTreeMap<usize, i64>, // node id -> address of the free block it stands for
    allocated: BTreeMap<String, (i64, i64)>, // name -> address, size
    head: Option<Node>,
}

impl FreeListAllocator {
    fn new(t: &Tracer, size: i64, fit: &str) -> FreeListAllocator {
        let mut allocator = FreeListAllocator {
            t: t.clone(),
            fit: fit.to_string(),
            // The first unit of every block is its header and holds the block's size.
            memory: t.array("memory", Self::header_row(size)),
            blocks: t.nodes("free list", "list"),
            start: BTreeMap::new(),
            allocated: BTreeMap::new(),
            head: None,
        };
        allocator.head = Some(allocator.new_free_block(0, size));
        allocator.blocks.pointer("head", allocator.head);
        allocator.show_free_space();
        allocator
    }

    /// Reserve `size` units for `name`. Return the address, or -1 if no free block is big enough.
    fn malloc(&mut self, name: &str, size: i64) -> i64 {
        let mut prev: Option<Node> = None;
        let mut node = self.head;
        let mut chosen: Option<Node> = None;
        let mut chosen_prev: Option<Node> = None;
        while let Some(n) = node {
            self.blocks.pointer("cur", n);
            let block = self.blocks.value(n);
            if block >= size {
                if self.fit == "first" {
                    chosen = Some(n);
                    chosen_prev = prev;
                    break;
                }
                if chosen.is_none_or(|c| {
                    (self.fit == "best" && block < self.blocks.peek(c))
                        || (self.fit == "worst" && block > self.blocks.peek(c))
                }) {
                    chosen = Some(n);
                    chosen_prev = prev;
                    self.blocks.pointer("choice", chosen);
                }
            }
            prev = Some(n);
            node = self.blocks.next(n);
        }
        if self.head.is_some() {
            self.blocks.drop("cur");
        }
        if chosen.is_some() && self.fit != "first" {
            self.blocks.drop("choice");
        }
        let Some(chosen) = chosen else {
            self.t.note(format!(
                "No free block holds {size} units, although {} units are free: {name} fails",
                self.total_free()
            ));
            return -1;
        };

        let address = self.start[&chosen.id()];
        let left = self.blocks.peek(chosen) - size;
        if left == 0 {
            // An exact fit: the whole block leaves the free list.
            match chosen_prev {
                None => {
                    self.head = self.blocks.next(chosen);
                    self.blocks.pointer("head", self.head);
                }
                Some(p) => {
                    let after = self.blocks.next(chosen);
                    self.blocks.set_next(p, after);
                }
            }
            self.blocks.free(chosen);
        } else {
            // Split: the front is handed out and the rest stays free.
            self.blocks.set_value(chosen, left);
            self.start.insert(chosen.id(), address + size);
            self.blocks.note(chosen, format!("@{}", address + size));
            self.memory.set(address + size, left);
        }
        self.memory.set(address, size);
        self.memory.range(name, address, address + size - 1);
        self.allocated.insert(name.to_string(), (address, size));
        self.show_free_space();
        address
    }

    /// Return `name`'s block to the free list, merging it with a free block on either side.
    /// A name that holds no block (its malloc failed) is ignored.
    fn free(&mut self, name: &str) {
        let Some((address, size)) = self.allocated.remove(name) else {
            return;
        };
        self.memory.range(name, 1, 0);
        // Find its place in address order: after prev, before node.
        let mut prev: Option<Node> = None;
        let mut node = self.head;
        while let Some(n) = node {
            if self.start[&n.id()] >= address {
                break;
            }
            self.blocks.pointer("cur", n);
            prev = Some(n);
            node = self.blocks.next(n);
        }
        if prev.is_some() {
            self.blocks.drop("cur");
        }
        let block = self.new_free_block(address, size);
        self.blocks.set_next(block, node);
        match prev {
            None => {
                self.head = Some(block);
                self.blocks.pointer("head", self.head);
            }
            Some(p) => self.blocks.set_next(p, block),
        }

        if let Some(n) = node
            && address + size == self.start[&n.id()]
        {
            // The block after is free too: absorb it.
            let following = self.blocks.value(n);
            self.blocks.set_value(block, size + following);
            self.memory.set(address, size + following);
            self.memory.set(address + size, 0); // its header is now ordinary space
            let after = self.blocks.next(n);
            self.blocks.set_next(block, after);
            self.blocks.free(n);
        }
        if let Some(p) = prev
            && self.start[&p.id()] + self.blocks.peek(p) == address
        {
            // The block before is free too: it absorbs this one.
            let preceding = self.blocks.value(p);
            let merged = preceding + self.blocks.peek(block);
            self.blocks.set_value(p, merged);
            self.memory.set(self.start[&p.id()], merged);
            self.memory.set(address, 0);
            let after = self.blocks.next(block);
            self.blocks.set_next(p, after);
            self.blocks.free(block);
        }
        self.show_free_space();
    }

    fn total_free(&self) -> i64 {
        let mut total = 0;
        let mut node = self.head;
        while let Some(n) = node {
            total += self.blocks.peek(n);
            node = self.blocks.next(n);
        }
        total
    }

    fn largest_free(&self) -> i64 {
        let mut largest = 0;
        let mut node = self.head;
        while let Some(n) = node {
            largest = largest.max(self.blocks.peek(n));
            node = self.blocks.next(n);
        }
        largest
    }

    fn header_row(size: i64) -> Vec<i64> {
        let mut units = vec![0; size as usize];
        units[0] = size;
        units
    }

    fn new_free_block(&mut self, address: i64, size: i64) -> Node {
        let node = self.blocks.create(size);
        self.blocks.note(node, format!("@{address}"));
        self.start.insert(node.id(), address);
        node
    }

    /// Fragmentation at a glance: all the free space, and the most of it one request can get.
    fn show_free_space(&self) {
        self.t.set("total free", self.total_free());
        self.t.set("largest free block", self.largest_free());
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut allocator = FreeListAllocator::new(t, input["size"].as_i64(), input["fit"].as_str());
    for request in input["requests"].as_array() {
        let kind = request[0].as_str();
        if kind == "malloc" {
            allocator.malloc(request[1].as_str(), request[2].as_i64());
        } else if kind == "free" {
            allocator.free(request[1].as_str());
        }
    }
}
