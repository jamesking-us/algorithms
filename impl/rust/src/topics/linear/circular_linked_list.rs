//! A circular linked list: the last node links back to the first, so the list has no end.

use algoviz::prelude::*;

/// A ring of nodes known by its tail. The head is the node after the tail, one step away.
struct CircularLinkedList {
    nodes: TracedNodes,
    tail: Option<Node>,
    size: usize,
}

impl CircularLinkedList {
    fn new(t: &Tracer) -> CircularLinkedList {
        CircularLinkedList { nodes: t.nodes("ring", "list"), tail: None, size: 0 }
    }

    /// Add a value before the head: the new node goes in after the tail.
    fn push_front(&mut self, value: i64) {
        let node = self.nodes.create(value);
        match self.tail {
            None => {
                self.nodes.set_next(node, node); // one node alone links to itself
                self.tail = Some(node);
                self.nodes.pointer("tail", self.tail);
            }
            Some(tail) => {
                let head = self.nodes.next(tail);
                self.nodes.set_next(node, head);
                self.nodes.set_next(tail, node);
            }
        }
        self.size += 1;
    }

    /// Add a value after the tail: the same two links as push_front, and then the tail moves on to it.
    fn push_back(&mut self, value: i64) {
        self.push_front(value);
        self.tail = self.tail.and_then(|tail| self.nodes.next(tail));
        self.nodes.pointer("tail", self.tail);
    }

    /// Make the head the tail. Nothing is relinked: only the tail moves one step.
    fn rotate(&mut self) {
        if let Some(tail) = self.tail {
            self.tail = self.nodes.next(tail);
            self.nodes.pointer("tail", self.tail);
        }
    }

    /// Unlink the node after `prev` and return its value.
    fn remove_after(&mut self, prev: Node) -> i64 {
        let target = self.nodes.next(prev).unwrap();
        let value = self.nodes.value(target);
        if target == prev {
            self.tail = None;
            self.nodes.pointer("tail", self.tail);
        } else {
            let after = self.nodes.next(target);
            self.nodes.set_next(prev, after);
            if Some(target) == self.tail {
                self.tail = Some(prev);
                self.nodes.pointer("tail", self.tail);
            }
        }
        self.nodes.free(target);
        self.size -= 1;
        value
    }

    /// Remove and return the head's value, or nothing if the ring is empty.
    fn pop_front(&mut self) -> Option<i64> {
        let tail = self.tail?;
        Some(self.remove_after(tail))
    }
}

/// Count round the ring and remove every `step`-th node until one is left. Returns the survivor's value.
fn josephus(ring: &mut CircularLinkedList, step: i64, out: &mut TracedList) -> Option<i64> {
    let mut prev = ring.tail?;
    while ring.size > 1 {
        for _ in 0..step - 1 {
            prev = ring.nodes.next(prev).unwrap();
            ring.nodes.pointer("prev", prev);
        }
        let removed = ring.remove_after(prev);
        out.append(removed);
    }
    ring.nodes.drop("prev");
    let tail = ring.tail.unwrap();
    Some(ring.nodes.value(tail))
}

pub fn run(input: &Json, t: &Tracer) {
    let mut ring = CircularLinkedList::new(t);
    for value in input["values"].as_array() {
        ring.push_back(value.as_i64());
    }
    let mut out: Option<TracedList> = None;
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "push_front" => ring.push_front(operation[1].as_i64()),
            "push_back" => ring.push_back(operation[1].as_i64()),
            "rotate" => ring.rotate(),
            "pop_front" => {
                ring.pop_front();
            }
            "josephus" => {
                let out = out.get_or_insert_with(|| t.list("removed"));
                if let Some(survivor) = josephus(&mut ring, operation[1].as_i64(), out) {
                    t.set("survivor", survivor);
                }
            }
            _ => {}
        }
    }
}
