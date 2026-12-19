//! A singly linked list: nodes that each hold a value and a link to the next node.

use algoviz::prelude::*;

struct SinglyLinkedList {
    nodes: TracedNodes,
    head: Option<Node>,
    tail: Option<Node>,
}

impl SinglyLinkedList {
    fn new(t: &Tracer) -> SinglyLinkedList {
        SinglyLinkedList { nodes: t.nodes("list", "list"), head: None, tail: None }
    }

    /// Add a value at the head. Constant time.
    fn push_front(&mut self, value: i64) {
        let node = self.nodes.create(value);
        self.nodes.set_next(node, self.head);
        self.head = Some(node);
        self.nodes.pointer("head", self.head);
        if self.tail.is_none() {
            self.tail = Some(node);
            self.nodes.pointer("tail", self.tail);
        }
    }

    /// Add a value at the tail. Constant time, because the list remembers its tail.
    fn push_back(&mut self, value: i64) {
        let node = self.nodes.create(value);
        match self.tail {
            None => {
                self.head = Some(node);
                self.nodes.pointer("head", self.head);
            }
            Some(tail) => self.nodes.set_next(tail, node),
        }
        self.tail = Some(node);
        self.nodes.pointer("tail", self.tail);
    }

    /// Return the first node holding the value, or `None`. Walks from the head.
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
        self.nodes.drop("cur");
        cur
    }

    /// Insert a value just after the first node holding `target`.
    fn insert_after(&mut self, target: i64, value: i64) -> bool {
        let Some(node) = self.find(target) else {
            return false;
        };
        let fresh = self.nodes.create(value);
        let after = self.nodes.next(node);
        self.nodes.set_next(fresh, after); // first, so the rest of the list is never lost
        self.nodes.set_next(node, fresh);
        if self.tail == Some(node) {
            self.tail = Some(fresh);
            self.nodes.pointer("tail", self.tail);
        }
        true
    }

    /// Unlink and release the first node holding the value.
    fn remove(&mut self, value: i64) -> bool {
        let mut prev: Option<Node> = None;
        let mut cur = self.head;
        self.nodes.pointer("cur", cur);
        while let Some(node) = cur {
            if self.nodes.value(node) == value {
                break;
            }
            prev = Some(node);
            cur = self.nodes.next(node);
            self.nodes.pointer("prev", prev);
            self.nodes.pointer("cur", cur);
        }
        if let Some(node) = cur {
            let after = self.nodes.next(node);
            match prev {
                None => {
                    self.head = after;
                    self.nodes.pointer("head", self.head);
                }
                Some(prev) => self.nodes.set_next(prev, after),
            }
            if self.tail == Some(node) {
                self.tail = prev;
                self.nodes.pointer("tail", self.tail);
            }
            self.nodes.free(node);
        }
        self.nodes.drop("prev");
        self.nodes.drop("cur");
        cur.is_some()
    }

    /// Reverse the list in place by turning every link around.
    fn reverse(&mut self) {
        let mut prev: Option<Node> = None;
        let mut cur = self.head;
        self.tail = self.head;
        self.nodes.pointer("tail", self.tail);
        while let Some(node) = cur {
            self.nodes.pointer("prev", prev);
            self.nodes.pointer("cur", node);
            let following = self.nodes.next(node);
            self.nodes.set_next(node, prev);
            prev = Some(node);
            cur = following;
        }
        self.head = prev;
        self.nodes.pointer("head", self.head);
        self.nodes.drop("prev");
        self.nodes.drop("cur");
    }
}

fn apply(items: &mut SinglyLinkedList, operation: &Json) {
    let arg = |k: usize| operation[k].as_i64();
    match operation[0].as_str() {
        "push_front" => items.push_front(arg(1)),
        "push_back" => items.push_back(arg(1)),
        "find" => {
            items.find(arg(1));
        }
        "insert_after" => {
            items.insert_after(arg(1), arg(2));
        }
        "remove" => {
            items.remove(arg(1));
        }
        "reverse" => items.reverse(),
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut items = SinglyLinkedList::new(t);
    for operation in input["operations"].as_array() {
        apply(&mut items, operation);
    }
}
