//! A queue: first in, first out. Built on singly linked nodes, it never fills up.

use algoviz::prelude::*;

struct Queue {
    t: Tracer,
    nodes: TracedNodes,
    front: Option<Node>, // the oldest value: the next to leave
    back: Option<Node>,  // the newest value
}

impl Queue {
    fn new(t: &Tracer) -> Queue {
        Queue { t: t.clone(), nodes: t.nodes("list", "list"), front: None, back: None }
    }

    /// Add a value at the back. Constant time.
    fn enqueue(&mut self, value: i64) {
        let node = self.nodes.create(value);
        match self.back {
            None => {
                self.front = Some(node);
                self.nodes.pointer("front", self.front);
            }
            Some(back) => self.nodes.set_next(back, node),
        }
        self.back = Some(node);
        self.nodes.pointer("back", self.back);
    }

    /// Remove the value at the front and return it, or nothing if the queue is empty.
    fn dequeue(&mut self) -> Option<i64> {
        let Some(node) = self.front else {
            self.t.note("The queue is empty: dequeue refused");
            return None;
        };
        let value = self.nodes.value(node);
        self.front = self.nodes.next(node);
        self.nodes.pointer("front", self.front);
        if self.front.is_none() {
            self.back = None;
            self.nodes.pointer("back", self.back);
        }
        self.nodes.free(node);
        Some(value)
    }

    /// Return the value at the front without removing it, or nothing if the queue is empty.
    fn peek(&self) -> Option<i64> {
        let Some(front) = self.front else {
            self.t.note("The queue is empty: nothing to peek at");
            return None;
        };
        Some(self.nodes.value(front))
    }
}

fn apply(queue: &mut Queue, operation: &Json) {
    match operation[0].as_str() {
        "enqueue" => queue.enqueue(operation[1].as_i64()),
        "dequeue" => {
            queue.dequeue();
        }
        "peek" => {
            queue.peek();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut queue = Queue::new(t);
    for operation in input["operations"].as_array() {
        apply(&mut queue, operation);
    }
}
