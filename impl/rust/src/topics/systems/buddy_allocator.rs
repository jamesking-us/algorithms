//! Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
//! request is rounded up to a power of two, and a larger free block is split in halves, called
//! buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
//! the two merge back into the block they were split from.

use std::collections::BTreeMap;

use algoviz::prelude::*;

struct BuddyAllocator {
    t: Tracer,
    top: i64, // the heap is one block of 2^top units
    memory: TracedArray,
    tree: TracedNodes,
    free_lists: TracedBuckets,
    blocks: BTreeMap<(i64, i64), Node>,    // (address, order) -> the block's node
    allocated: BTreeMap<String, [i64; 3]>, // name -> address, order, units asked for
    wasted: i64,
}

impl BuddyAllocator {
    fn new(t: &Tracer, size: i64) -> BuddyAllocator {
        let top = Self::order_for(size);
        let mut allocator = BuddyAllocator {
            t: t.clone(),
            top,
            // The first unit of every block, free or allocated, holds the block's size.
            memory: t.array("memory", Self::header_row(size)),
            tree: t.nodes("blocks", "tree"),
            free_lists: t.buckets("free lists", top + 1), // list k holds the free blocks of 2^k units
            blocks: BTreeMap::new(),
            allocated: BTreeMap::new(),
            wasted: 0,
        };
        let root = allocator.new_block(0, top);
        allocator.tree.pointer("root", root);
        allocator.free_lists.put_labelled(top, 0, "@0");
        allocator
    }

    /// Give `name` a block of at least `units` units. Return its address, or -1.
    fn malloc(&mut self, name: &str, units: i64) -> i64 {
        let order = Self::order_for(units);
        let mut k = order;
        while k <= self.top {
            self.free_lists.probe(k);
            if self.free_lists.size(k) > 0 {
                break;
            }
            k += 1; // nothing free of this size: look at the next size up
        }
        if k > self.top {
            self.t.note(format!("No free block has {} or more units: {name} fails", 1i64 << order));
            return -1;
        }

        let address = self.free_lists.key(k, 0);
        self.free_lists.remove(k, 0);
        while k > order {
            // Split: keep the lower half and put its buddy, the upper half, on the free list.
            k -= 1;
            let buddy = address + (1 << k);
            let parent = self.blocks[&(address, k + 1)];
            self.tree.mark(parent, "visited");
            let lower = self.new_block(address, k);
            self.tree.set_left(parent, lower);
            let upper = self.new_block(buddy, k);
            self.tree.set_right(parent, upper);
            self.memory.set(address, 1i64 << k);
            self.memory.set(buddy, 1i64 << k);
            self.free_lists.put_labelled(k, buddy, &format!("@{buddy}"));
        }
        self.tree.mark(self.blocks[&(address, order)], "done");
        self.memory.range(name, address, address + (1 << order) - 1);
        self.allocated.insert(name.to_string(), [address, order, units]);
        self.wasted += (1 << order) - units;
        self.t.set("wasted inside blocks", self.wasted);
        address
    }

    /// Return `name`'s block, merging it with its buddy for as long as the buddy is free.
    /// A name that holds no block is ignored.
    fn free(&mut self, name: &str) {
        let Some([mut address, mut order, units]) = self.allocated.remove(name) else {
            return;
        };
        self.wasted -= (1 << order) - units;
        self.t.set("wasted inside blocks", self.wasted);
        self.memory.range(name, 1, 0);
        self.tree.mark(self.blocks[&(address, order)], "idle");
        while order < self.top {
            let buddy = address ^ (1 << order); // the other half of the block this one was split from
            self.free_lists.probe(order);
            let mut found = None;
            for i in 0..self.free_lists.size(order) {
                if self.free_lists.key(order, i) == buddy {
                    found = Some(i);
                    break;
                }
            }
            let Some(found) = found else {
                break; // the buddy is in use, or split: no merge
            };
            self.free_lists.remove(order, found);
            let low = address.min(buddy);
            self.memory.set(address.max(buddy), 0); // the upper half's header becomes ordinary space
            self.memory.set(low, 1i64 << (order + 1));
            let lower = self.take((low, order));
            self.tree.free(lower);
            let upper = self.take((low + (1 << order), order));
            self.tree.free(upper);
            self.tree.mark(self.blocks[&(low, order + 1)], "idle");
            address = low;
            order += 1;
        }
        self.free_lists.put_labelled(order, address, &format!("@{address}"));
    }

    /// The smallest k with 2^k >= units.
    fn order_for(units: i64) -> i64 {
        let mut order = 0;
        while (1i64 << order) < units {
            order += 1;
        }
        order
    }

    fn header_row(size: i64) -> Vec<i64> {
        let mut units = vec![0; size as usize];
        units[0] = size;
        units
    }

    fn new_block(&mut self, address: i64, order: i64) -> Node {
        let node = self.tree.create(1i64 << order);
        self.tree.note(node, format!("@{address}"));
        self.blocks.insert((address, order), node);
        node
    }

    fn take(&mut self, key: (i64, i64)) -> Node {
        self.blocks.remove(&key).unwrap()
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Allocated");
    t.legend("visited", "Split");
    let mut allocator = BuddyAllocator::new(t, input["size"].as_i64());
    for request in input["requests"].as_array() {
        let kind = request[0].as_str();
        if kind == "malloc" {
            allocator.malloc(request[1].as_str(), request[2].as_i64());
        } else if kind == "free" {
            allocator.free(request[1].as_str());
        }
    }
}
