//! A stack: last in, first out. Built on an array of fixed capacity.

use algoviz::prelude::*;

struct Stack {
    t: Tracer,
    items: TracedArray,
    top: i64, // index of the newest value; -1 when the stack is empty
}

impl Stack {
    fn new(t: &Tracer, capacity: usize) -> Stack {
        Stack { t: t.clone(), items: t.array("items", vec![0; capacity]), top: -1 }
    }

    /// Put a value on top. Refused when every slot is in use.
    fn push(&mut self, value: i64) -> bool {
        if self.top == self.items.size() as i64 - 1 {
            self.t.note("The stack is full: push refused");
            return false;
        }
        self.top += 1;
        self.items.pointer("top", self.top);
        self.items.set(self.top, value);
        self.items.range("in use", 0, self.top);
        true
    }

    /// Take the top value off and return it, or nothing if the stack is empty.
    fn pop(&mut self) -> Option<i64> {
        if self.top == -1 {
            self.t.note("The stack is empty: pop refused");
            return None;
        }
        let value = self.items.get(self.top);
        self.top -= 1; // the value stays in its slot, but the slot is no longer in use
        self.items.pointer("top", self.top);
        self.items.range("in use", 0, self.top);
        Some(value)
    }

    /// Return the top value without removing it, or nothing if the stack is empty.
    fn peek(&self) -> Option<i64> {
        if self.top == -1 {
            self.t.note("The stack is empty: nothing to peek at");
            return None;
        }
        Some(self.items.get(self.top))
    }
}

fn apply(stack: &mut Stack, operation: &Json) {
    match operation[0].as_str() {
        "push" => {
            stack.push(operation[1].as_i64());
        }
        "pop" => {
            stack.pop();
        }
        "peek" => {
            stack.peek();
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut stack = Stack::new(t, input["capacity"].as_usize());
    for operation in input["operations"].as_array() {
        apply(&mut stack, operation);
    }
}
