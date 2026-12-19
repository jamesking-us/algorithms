//! An XOR linked list: a doubly linked list in which each node keeps one link, the address of
//! the node before it xor the address of the node after it.

use algoviz::prelude::*;

const VALUE: i64 = 0; // the rows of the memory table
const LINK: i64 = 1;
const NULL: i64 = 0; // the address of no node

/// x written in `width` binary digits.
fn binary(x: i64, width: i64) -> String {
    (0..width).rev().map(|k| if ((x >> k) & 1) == 1 { '1' } else { '0' }).collect()
}

fn address_labels(capacity: i64) -> Vec<String> {
    (1..=capacity).map(|a| a.to_string()).collect()
}

/// The number of binary digits in x.
fn bit_length(mut x: i64) -> i64 {
    let mut length = 0;
    while x > 0 {
        length += 1;
        x >>= 1;
    }
    length
}

/// A list of integers stored in a small memory of numbered cells.
///
/// The node at address a keeps its value in memory[value][a] and, in memory[link][a],
/// prev xor next: the addresses of its two neighbours combined into one number. Address 0
/// means no node, so the ends of the list keep the address of their only neighbour.
struct XorLinkedList {
    t: Tracer,
    capacity: i64,
    width: i64,
    memory: TracedGrid,
    free: Vec<i64>, // the allocator hands out the first free address
    used: Vec<bool>,
    head: i64,
    tail: i64,
    count: i64,
}

impl XorLinkedList {
    fn new(t: &Tracer, capacity: i64, addresses: Vec<i64>) -> XorLinkedList {
        let length = bit_length(capacity);
        let items = XorLinkedList {
            t: t.clone(),
            capacity,
            width: if length > 4 { length } else { 4 },
            memory: t.table("memory", &["value", "link"], &address_labels(capacity)),
            free: addresses,
            used: vec![false; (capacity + 1) as usize],
            head: NULL,
            tail: NULL,
            count: 0,
        };
        t.legend("active", "Current node");
        t.legend("visited", "Passed");
        items
    }

    fn is_node(&self, address: i64) -> bool {
        address <= self.capacity && self.used[address as usize]
    }

    /// Add a value before the head. Returns false if memory is full.
    fn push_front(&mut self, value: i64) -> bool {
        if self.free.is_empty() {
            self.t.note("No free address: memory is full");
            return false;
        }
        let address = self.allocate();
        self.memory.set(VALUE, address - 1, value);
        self.memory.set(LINK, address - 1, NULL ^ self.head); // no node before it, the old head after it
        if self.head != NULL {
            self.relink(self.head, NULL, address); // the old head's prev was 0 and is now the new node
        } else {
            self.tail = address;
        }
        self.head = address;
        self.count += 1;
        self.show_ends();
        true
    }

    /// Add a value after the tail. Returns false if memory is full.
    fn push_back(&mut self, value: i64) -> bool {
        if self.free.is_empty() {
            self.t.note("No free address: memory is full");
            return false;
        }
        let address = self.allocate();
        self.memory.set(VALUE, address - 1, value);
        self.memory.set(LINK, address - 1, self.tail ^ NULL); // the old tail before it, no node after it
        if self.tail != NULL {
            self.relink(self.tail, NULL, address); // the old tail's next was 0 and is now the new node
        } else {
            self.head = address;
        }
        self.tail = address;
        self.count += 1;
        self.show_ends();
        true
    }

    /// Remove the head and return its value, or nothing if the list is empty.
    fn pop_front(&mut self) -> Option<i64> {
        if self.head == NULL {
            self.t.note("The list is empty");
            return None;
        }
        let address = self.head;
        let value = self.memory.get(VALUE, address - 1);
        let after = self.memory.get(LINK, address - 1) ^ NULL; // the head has no node before it
        if after != NULL {
            self.relink(after, address, NULL);
        } else {
            self.tail = NULL;
        }
        self.head = after;
        self.release(address);
        self.count -= 1;
        self.show_ends();
        Some(value)
    }

    /// Remove the tail and return its value, or nothing if the list is empty.
    fn pop_back(&mut self) -> Option<i64> {
        if self.tail == NULL {
            self.t.note("The list is empty");
            return None;
        }
        let address = self.tail;
        let value = self.memory.get(VALUE, address - 1);
        let before = self.memory.get(LINK, address - 1) ^ NULL; // the tail has no node after it
        if before != NULL {
            self.relink(before, address, NULL);
        } else {
            self.head = NULL;
        }
        self.tail = before;
        self.release(address);
        self.count -= 1;
        self.show_ends();
        Some(value)
    }

    /// The values met going from `cur` away from its neighbour `prev`, to the end of the list.
    ///
    /// At each node the address ahead is prev xor link: knowing where we came from cancels
    /// it out of the link and leaves where we go next.
    fn walk(&mut self, mut prev: i64, mut cur: i64) -> Vec<i64> {
        let mut values: Vec<i64> = Vec::new();
        let mut passed: Vec<i64> = Vec::new();
        let mut shown = String::new();
        let mut steps = 0;
        while cur != NULL && steps < self.count {
            if !self.is_node(cur) {
                self.t.note(format!("Address {cur} holds no node: the two addresses were not neighbours"));
                break;
            }
            self.t.set("prev", prev);
            self.t.set("cur", cur);
            self.memory.mark(VALUE, cur - 1, "active");
            let value = self.memory.get(VALUE, cur - 1);
            values.push(value);
            if values.len() > 1 {
                shown.push(' ');
            }
            shown += &value.to_string();
            self.t.set("values", shown.as_str());
            let link = self.memory.get(LINK, cur - 1);
            let ahead = prev ^ link;
            let w = self.width;
            self.t.set(
                "next",
                format!("prev xor link = {} xor {} = {} = {ahead}", binary(prev, w), binary(link, w), binary(ahead, w)),
            );
            self.memory.mark(VALUE, cur - 1, "visited");
            passed.push(cur);
            prev = cur;
            cur = ahead;
            steps += 1;
        }
        for address in passed {
            self.memory.mark(VALUE, address - 1, "idle");
        }
        for name in ["prev", "cur", "next"] {
            self.t.set(name, Json::Null);
        }
        values
    }

    /// Head to tail: start at the head, with 0 as the node before it.
    fn forward(&mut self) -> Vec<i64> {
        self.t.note("Forward: start at the head, whose previous address is 0");
        self.walk(NULL, self.head)
    }

    /// Tail to head: the same walk, started from the other end.
    fn backward(&mut self) -> Vec<i64> {
        self.t.note("Backward: the same steps, starting at the tail with 0 as the node after it");
        self.walk(NULL, self.tail)
    }

    /// Try to walk from one address alone. Its link mixes two unknown addresses.
    fn start(&mut self, address: i64) {
        if !self.is_node(address) {
            self.t.note(format!("Address {address} holds no node"));
            return;
        }
        self.memory.mark(VALUE, address - 1, "active");
        let link = self.memory.get(LINK, address - 1);
        let w = self.width;
        let mut shown = binary(link, w);
        let mut pairs = 0;
        for a in 0..(1 << w) {
            let b = a ^ link;
            if a <= b && pairs < 4 {
                shown += &format!(" = {} xor {}", binary(a, w), binary(b, w));
                pairs += 1;
            }
        }
        self.t.set("link", shown);
        self.t.note(format!(
            "Only address {address}: its link {link} is prev xor next, one number for two unknowns, so neither neighbour can be found"
        ));
        self.memory.mark(VALUE, address - 1, "idle");
        self.t.set("link", Json::Null);
    }

    fn allocate(&mut self) -> i64 {
        let address = self.free.remove(0);
        self.used[address as usize] = true;
        address
    }

    fn release(&mut self, address: i64) {
        self.memory.clear(VALUE, address - 1);
        self.memory.clear(LINK, address - 1);
        self.used[address as usize] = false;
        self.free.insert(0, address);
    }

    fn show_ends(&self) {
        self.t.set("relink", Json::Null);
        self.t.set("head", self.head);
        self.t.set("tail", self.tail);
    }

    /// Replace neighbour `old` by `fresh` in the link at `address`: link xor old xor fresh.
    fn relink(&mut self, address: i64, old: i64, fresh: i64) {
        let link = self.memory.get(LINK, address - 1);
        let w = self.width;
        let changed = link ^ old ^ fresh;
        self.t.set(
            "relink",
            format!("{} xor {} xor {} = {}", binary(link, w), binary(old, w), binary(fresh, w), binary(changed, w)),
        );
        self.memory.set(LINK, address - 1, changed);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let addresses = input["addresses"].as_i64_vec();
    let mut items = XorLinkedList::new(t, input["capacity"].as_i64(), addresses);
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "push_front" => {
                items.push_front(operation[1].as_i64());
            }
            "push_back" => {
                items.push_back(operation[1].as_i64());
            }
            "pop_front" => {
                items.pop_front();
            }
            "pop_back" => {
                items.pop_back();
            }
            "forward" => {
                items.forward();
            }
            "backward" => {
                items.backward();
            }
            "start" => items.start(operation[1].as_i64()),
            "walk" => {
                items.walk(operation[1].as_i64(), operation[2].as_i64());
            }
            _ => {}
        }
    }
}
