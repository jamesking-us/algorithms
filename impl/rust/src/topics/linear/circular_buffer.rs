//! A circular buffer: a queue in a fixed array whose two ends wrap around to the start.

use algoviz::prelude::*;

struct CircularBuffer {
    t: Tracer,
    capacity: usize,
    items: TracedArray,
    head: usize, // index of the oldest value: the next to leave
    tail: usize, // index of the slot the next value goes into
    count: usize,
}

impl CircularBuffer {
    fn new(t: &Tracer, capacity: usize) -> CircularBuffer {
        let buffer = CircularBuffer {
            t: t.clone(),
            capacity,
            items: t.array("items", vec![0; capacity]),
            head: 0,
            tail: 0,
            count: 0,
        };
        buffer.items.pointer("head", buffer.head);
        buffer.items.pointer("tail", buffer.tail);
        buffer.t.set("count", buffer.count);
        buffer
    }

    /// Store a value at the tail. Refused when every slot is in use.
    fn enqueue(&mut self, value: i64) -> bool {
        if self.count == self.capacity {
            self.t.note("The buffer is full: enqueue refused");
            return false;
        }
        self.items.set(self.tail, value);
        self.items.mark(self.tail, "active");
        self.tail = (self.tail + 1) % self.capacity; // past the last slot comes slot 0
        self.items.pointer("tail", self.tail);
        self.count += 1;
        self.t.set("count", self.count);
        true
    }

    /// Take the oldest value from the head and return it, or nothing if the buffer is empty.
    fn dequeue(&mut self) -> Option<i64> {
        if self.count == 0 {
            self.t.note("The buffer is empty: dequeue refused");
            return None;
        }
        let value = self.items.get(self.head);
        self.items.mark(self.head, "idle");
        self.head = (self.head + 1) % self.capacity;
        self.items.pointer("head", self.head);
        self.count -= 1;
        self.t.set("count", self.count);
        Some(value)
    }
}

fn apply(buffer: &mut CircularBuffer, operation: &Json) {
    match operation[0].as_str() {
        "enqueue" => {
            buffer.enqueue(operation[1].as_i64());
        }
        "dequeue" => {
            buffer.dequeue();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut buffer = CircularBuffer::new(t, input["capacity"].as_usize());
    for operation in input["operations"].as_array() {
        apply(&mut buffer, operation);
    }
}
