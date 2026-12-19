//! A deque (double-ended queue): values go in and out at both ends of a circular array.

use algoviz::prelude::*;

struct Deque {
    t: Tracer,
    capacity: usize,
    items: TracedArray,
    front: usize, // index of the first value
    back: usize,  // index of the slot just past the last value
    count: usize,
}

impl Deque {
    fn new(t: &Tracer, capacity: usize) -> Deque {
        let deque =
            Deque { t: t.clone(), capacity, items: t.array("items", vec![0; capacity]), front: 0, back: 0, count: 0 };
        deque.items.pointer("front", deque.front);
        deque.items.pointer("back", deque.back);
        deque.t.set("count", deque.count);
        deque
    }

    /// Add a value at the back. Refused when every slot is in use.
    fn push_back(&mut self, value: i64) -> bool {
        if self.count == self.capacity {
            self.t.note("The deque is full: push refused");
            return false;
        }
        self.items.set(self.back, value);
        self.items.mark(self.back, "active");
        self.back = (self.back + 1) % self.capacity;
        self.items.pointer("back", self.back);
        self.count += 1;
        self.t.set("count", self.count);
        true
    }

    /// Add a value at the front. Refused when every slot is in use.
    fn push_front(&mut self, value: i64) -> bool {
        if self.count == self.capacity {
            self.t.note("The deque is full: push refused");
            return false;
        }
        self.front = (self.front + self.capacity - 1) % self.capacity; // before slot 0 comes the last slot
        self.items.pointer("front", self.front);
        self.items.set(self.front, value);
        self.items.mark(self.front, "active");
        self.count += 1;
        self.t.set("count", self.count);
        true
    }

    /// Remove the first value and return it, or nothing if the deque is empty.
    fn pop_front(&mut self) -> Option<i64> {
        if self.count == 0 {
            self.t.note("The deque is empty: pop refused");
            return None;
        }
        let value = self.items.get(self.front);
        self.items.mark(self.front, "idle");
        self.front = (self.front + 1) % self.capacity;
        self.items.pointer("front", self.front);
        self.count -= 1;
        self.t.set("count", self.count);
        Some(value)
    }

    /// Remove the last value and return it, or nothing if the deque is empty.
    fn pop_back(&mut self) -> Option<i64> {
        if self.count == 0 {
            self.t.note("The deque is empty: pop refused");
            return None;
        }
        self.back = (self.back + self.capacity - 1) % self.capacity;
        self.items.pointer("back", self.back);
        let value = self.items.get(self.back);
        self.items.mark(self.back, "idle");
        self.count -= 1;
        self.t.set("count", self.count);
        Some(value)
    }
}

fn apply(deque: &mut Deque, operation: &Json) {
    match operation[0].as_str() {
        "push_front" => {
            deque.push_front(operation[1].as_i64());
        }
        "push_back" => {
            deque.push_back(operation[1].as_i64());
        }
        "pop_front" => {
            deque.pop_front();
        }
        "pop_back" => {
            deque.pop_back();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut deque = Deque::new(t, input["capacity"].as_usize());
    for operation in input["operations"].as_array() {
        apply(&mut deque, operation);
    }
}
