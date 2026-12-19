//! Queues, stacks, lists and priority queues, drawn as side panels.
//!
//! The integer kinds are generic over the integer type, which Rust infers from the first push:
//! a queue of graph nodes pushed as `usize` pops `usize`. The `Symbol` kinds hold short strings.

use std::collections::VecDeque;
use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields, optional};
use crate::{Int, Num, Tracer};

fn seq_new(t: &Tracer, id: &str, kind: &str, of: Option<&str>, at: Where) {
    t.emit("seq.new", fields!["id" => id, "kind" => kind, "of" => optional(of)], at);
}

/// A first-in, first-out queue of integers.
pub struct TracedQueue<T: Int = i64> {
    t: Tracer,
    id: String,
    items: VecDeque<T>,
}

impl<T: Int> TracedQueue<T> {
    pub(crate) fn new(t: &Tracer, id: &str, of: Option<&str>, at: Where) -> Self {
        seq_new(t, id, "queue", of, at);
        TracedQueue {
            t: t.clone(),
            id: id.to_string(),
            items: VecDeque::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    /// The value at the front, untraced.
    pub fn front(&self) -> T {
        *self.items.front().expect("the queue is empty")
    }

    /// Add to the back.
    #[track_caller]
    pub fn push(&mut self, value: T) {
        self.items.push_back(value);
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value.to_i64()],
            Location::caller(),
        );
    }

    /// Take from the front.
    #[track_caller]
    pub fn pop(&mut self) -> T {
        let value = self.items.pop_front().expect("the queue is empty");
        self.t
            .emit("seq.pop_front", fields!["id" => &self.id], Location::caller());
        value
    }
}

/// A last-in, first-out stack of integers.
pub struct TracedStack<T: Int = i64> {
    t: Tracer,
    id: String,
    items: Vec<T>,
}

impl<T: Int> TracedStack<T> {
    pub(crate) fn new(t: &Tracer, id: &str, of: Option<&str>, at: Where) -> Self {
        seq_new(t, id, "stack", of, at);
        TracedStack {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    /// The value on top, untraced.
    pub fn top(&self) -> T {
        *self.items.last().expect("the stack is empty")
    }

    #[track_caller]
    pub fn push(&mut self, value: T) {
        self.items.push(value);
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value.to_i64()],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn pop(&mut self) -> T {
        let value = self.items.pop().expect("the stack is empty");
        self.t
            .emit("seq.pop_back", fields!["id" => &self.id], Location::caller());
        value
    }
}

/// A growing list of integers, for showing output such as a visiting order.
pub struct TracedList<T: Int = i64> {
    t: Tracer,
    id: String,
    items: Vec<T>,
}

impl<T: Int> TracedList<T> {
    pub(crate) fn new(t: &Tracer, id: &str, of: Option<&str>, at: Where) -> Self {
        seq_new(t, id, "list", of, at);
        TracedList {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    /// Item i, untraced.
    pub fn get(&self, i: impl Int) -> T {
        self.items[index(i)]
    }

    /// All the items, untraced.
    pub fn items(&self) -> &[T] {
        &self.items
    }

    #[track_caller]
    pub fn append(&mut self, value: T) {
        self.items.push(value);
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value.to_i64()],
            Location::caller(),
        );
    }
}

/// A queue that always pops the value with the smallest priority. Ties go to the smaller value,
/// then to the earlier push, in every language.
pub struct TracedPriorityQueue<T: Int = i64> {
    t: Tracer,
    id: String,
    items: Vec<(f64, T)>, // sorted by (priority, value), stable
}

impl<T: Int> TracedPriorityQueue<T> {
    pub(crate) fn new(t: &Tracer, id: &str, of: Option<&str>, at: Where) -> Self {
        seq_new(t, id, "priority", of, at);
        TracedPriorityQueue {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    /// The smallest priority, untraced.
    pub fn min_priority(&self) -> f64 {
        self.items.first().expect("the priority queue is empty").0
    }

    /// The value that would be popped next, untraced.
    pub fn front(&self) -> T {
        self.items.first().expect("the priority queue is empty").1
    }

    #[track_caller]
    pub fn push(&mut self, value: T, priority: impl Num) {
        let priority = priority.to_f64();
        let v = value.to_i64();
        let i = self
            .items
            .iter()
            .take_while(|(p, x)| *p < priority || (*p == priority && x.to_i64() <= v))
            .count();
        self.items.insert(i, (priority, value));
        self.t.emit(
            "seq.insert",
            fields!["id" => &self.id, "i" => i, "value" => v, "priority" => priority],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn pop(&mut self) -> T {
        if self.items.is_empty() {
            panic!("the priority queue is empty");
        }
        let (_, value) = self.items.remove(0);
        self.t
            .emit("seq.pop_front", fields!["id" => &self.id], Location::caller());
        value
    }
}

/// A last-in, first-out stack of short strings, such as operators or brackets.
pub struct TracedSymbolStack {
    t: Tracer,
    id: String,
    items: Vec<String>,
}

impl TracedSymbolStack {
    pub(crate) fn new(t: &Tracer, id: &str, at: Where) -> Self {
        seq_new(t, id, "stack", None, at);
        TracedSymbolStack {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    pub fn top(&self) -> &str {
        self.items.last().expect("the stack is empty")
    }

    #[track_caller]
    pub fn push(&mut self, value: &str) {
        self.items.push(value.to_string());
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn pop(&mut self) -> String {
        let value = self.items.pop().expect("the stack is empty");
        self.t
            .emit("seq.pop_back", fields!["id" => &self.id], Location::caller());
        value
    }
}

/// A first-in, first-out queue of short strings, such as process names.
pub struct TracedSymbolQueue {
    t: Tracer,
    id: String,
    items: VecDeque<String>,
}

impl TracedSymbolQueue {
    pub(crate) fn new(t: &Tracer, id: &str, at: Where) -> Self {
        seq_new(t, id, "queue", None, at);
        TracedSymbolQueue {
            t: t.clone(),
            id: id.to_string(),
            items: VecDeque::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    pub fn front(&self) -> &str {
        self.items.front().expect("the queue is empty")
    }

    #[track_caller]
    pub fn push(&mut self, value: &str) {
        self.items.push_back(value.to_string());
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn pop(&mut self) -> String {
        let value = self.items.pop_front().expect("the queue is empty");
        self.t
            .emit("seq.pop_front", fields!["id" => &self.id], Location::caller());
        value
    }
}

/// A growing list of short strings.
pub struct TracedSymbolList {
    t: Tracer,
    id: String,
    items: Vec<String>,
}

impl TracedSymbolList {
    pub(crate) fn new(t: &Tracer, id: &str, at: Where) -> Self {
        seq_new(t, id, "list", None, at);
        TracedSymbolList {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    pub fn get(&self, i: impl Int) -> &str {
        &self.items[index(i)]
    }

    pub fn items(&self) -> &[String] {
        &self.items
    }

    #[track_caller]
    pub fn append(&mut self, value: &str) {
        self.items.push(value.to_string());
        self.t.emit(
            "seq.push_back",
            fields!["id" => &self.id, "value" => value],
            Location::caller(),
        );
    }
}

/// A priority queue of short strings. Ties go to the string that comes first by character code
/// (byte order, as Rust compares strings), then to the earlier push.
pub struct TracedSymbolPriorityQueue {
    t: Tracer,
    id: String,
    items: Vec<(f64, String)>,
}

impl TracedSymbolPriorityQueue {
    pub(crate) fn new(t: &Tracer, id: &str, at: Where) -> Self {
        seq_new(t, id, "priority", None, at);
        TracedSymbolPriorityQueue {
            t: t.clone(),
            id: id.to_string(),
            items: Vec::new(),
        }
    }

    pub fn size(&self) -> usize {
        self.items.len()
    }

    pub fn is_empty(&self) -> bool {
        self.items.is_empty()
    }

    pub fn min_priority(&self) -> f64 {
        self.items.first().expect("the priority queue is empty").0
    }

    pub fn front(&self) -> &str {
        &self.items.first().expect("the priority queue is empty").1
    }

    #[track_caller]
    pub fn push(&mut self, value: &str, priority: impl Num) {
        let priority = priority.to_f64();
        let i = self
            .items
            .iter()
            .take_while(|(p, x)| *p < priority || (*p == priority && x.as_str() <= value))
            .count();
        self.items.insert(i, (priority, value.to_string()));
        self.t.emit(
            "seq.insert",
            fields!["id" => &self.id, "i" => i, "value" => value, "priority" => priority],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn pop(&mut self) -> String {
        if self.items.is_empty() {
            panic!("the priority queue is empty");
        }
        let (_, value) = self.items.remove(0);
        self.t
            .emit("seq.pop_front", fields!["id" => &self.id], Location::caller());
        value
    }
}
