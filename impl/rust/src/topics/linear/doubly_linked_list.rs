//! A doubly linked list: nodes that each hold a value and links to both neighbours.

use algoviz::prelude::*;

struct DoublyLinkedList {
    t: Tracer,
    nodes: TracedNodes,
    head: Option<Node>,
    tail: Option<Node>,
}

impl DoublyLinkedList {
    fn new(t: &Tracer) -> DoublyLinkedList {
        DoublyLinkedList { t: t.clone(), nodes: t.nodes("list", "list"), head: None, tail: None }
    }

    /// Add a value at the head. Constant time.
    fn push_front(&mut self, value: i64) {
        let node = self.nodes.create(value);
        match self.head {
            None => {
                self.tail = Some(node);
                self.nodes.pointer("tail", self.tail);
            }
            Some(head) => {
                self.nodes.set_next(node, head); // the new node's own link first
                self.nodes.set_prev(head, node);
            }
        }
        self.head = Some(node);
        self.nodes.pointer("head", self.head);
    }

    /// Add a value at the tail. Constant time.
    fn push_back(&mut self, value: i64) {
        let node = self.nodes.create(value);
        match self.tail {
            None => {
                self.head = Some(node);
                self.nodes.pointer("head", self.head);
            }
            Some(tail) => {
                self.nodes.set_prev(node, tail); // the new node's own link first
                self.nodes.set_next(tail, node);
            }
        }
        self.tail = Some(node);
        self.nodes.pointer("tail", self.tail);
    }

    /// Remove the head and return its value, or nothing if the list is empty. Constant time.
    fn pop_front(&mut self) -> Option<i64> {
        let Some(node) = self.head else {
            self.t.note("The list is empty: nothing to pop");
            return None;
        };
        let value = self.nodes.value(node);
        self.unlink(node);
        Some(value)
    }

    /// Remove the tail and return its value, or nothing if the list is empty. Constant time.
    fn pop_back(&mut self) -> Option<i64> {
        let Some(node) = self.tail else {
            self.t.note("The list is empty: nothing to pop");
            return None;
        };
        let value = self.nodes.value(node);
        self.unlink(node);
        Some(value)
    }

    /// Walk from the head to the first node holding the value. Leaves `cur` showing.
    fn find(&mut self, value: i64) -> Option<Node> {
        let mut cur = self.head;
        self.nodes.pointer("cur", cur);
        while let Some(node) = cur {
            if self.nodes.value(node) == value {
                break;
            }
            cur = self.nodes.next(node);
            self.nodes.pointer("cur", cur);
        }
        cur
    }

    /// Insert a value just after the first node holding `target`.
    fn insert_after(&mut self, target: i64, value: i64) -> bool {
        let found = self.find(target);
        if let Some(node) = found {
            let fresh = self.nodes.create(value);
            let after = self.nodes.next(node);
            self.nodes.set_prev(fresh, node); // the new node's two links first:
            self.nodes.set_next(fresh, after); // so far nothing in the list has changed
            self.nodes.set_next(node, fresh);
            match after {
                None => {
                    self.tail = Some(fresh);
                    self.nodes.pointer("tail", self.tail);
                }
                Some(after) => self.nodes.set_prev(after, fresh),
            }
        }
        self.nodes.drop("cur");
        found.is_some()
    }

    /// Unlink and release the first node holding the value.
    fn remove(&mut self, value: i64) -> bool {
        let found = self.find(value);
        if let Some(node) = found {
            self.unlink(node);
        }
        self.nodes.drop("cur");
        found.is_some()
    }

    /// Take a node out of the list. It knows both neighbours, so nothing is searched for.
    fn unlink(&mut self, node: Node) {
        let before = self.nodes.prev(node);
        let after = self.nodes.next(node);
        match before {
            None => {
                self.head = after;
                self.nodes.pointer("head", self.head);
            }
            Some(before) => self.nodes.set_next(before, after),
        }
        match after {
            None => {
                self.tail = before;
                self.nodes.pointer("tail", self.tail);
            }
            Some(after) => self.nodes.set_prev(after, before),
        }
        self.nodes.free(node);
    }
}

fn apply(items: &mut DoublyLinkedList, operation: &Json) {
    let arg = |k: usize| operation[k].as_i64();
    match operation[0].as_str() {
        "push_front" => items.push_front(arg(1)),
        "push_back" => items.push_back(arg(1)),
        "pop_front" => {
            items.pop_front();
        }
        "pop_back" => {
            items.pop_back();
        }
        "insert_after" => {
            items.insert_after(arg(1), arg(2));
        }
        "remove" => {
            items.remove(arg(1));
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut items = DoublyLinkedList::new(t);
    for operation in input["operations"].as_array() {
        apply(&mut items, operation);
    }
}
