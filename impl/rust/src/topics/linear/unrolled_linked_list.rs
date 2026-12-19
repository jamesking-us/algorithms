//! Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
//! splits in two when a value is inserted into it; a node less than half full after a deletion borrows
//! from or merges with the next one.

use algoviz::prelude::*;

/// A node's values as its note shows them.
fn spell(values: &[i64]) -> String {
    values.iter().map(|v| v.to_string()).collect::<Vec<_>>().join(" ")
}

/// Nodes in a chain, each holding between capacity / 2 and capacity values in order.
///
/// Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
/// with the values themselves in its note: the count is what a search reads to skip the node.
struct UnrolledLinkedList {
    t: Tracer,
    capacity: usize,
    half: usize, // the fewest values a node other than the last should hold
    nodes: TracedNodes,
    values: Vec<Vec<i64>>, // values[node id]: the array the node holds
    head: Option<Node>,
    size: usize,
}

impl UnrolledLinkedList {
    fn new(t: &Tracer, capacity: usize) -> UnrolledLinkedList {
        UnrolledLinkedList {
            t: t.clone(),
            capacity,
            half: capacity / 2,
            nodes: t.nodes("list", "list"),
            values: Vec::new(),
            head: None,
            size: 0,
        }
    }

    /// Put `value` in at position `index`, splitting the node first if it is full.
    fn insert(&mut self, index: usize, value: i64) {
        self.t.set("index", index);
        if self.head.is_none() {
            self.head = Some(self.create(vec![value]));
            self.nodes.pointer("head", self.head);
            self.size += 1;
            return;
        }
        let (_, mut node, mut i) = self.find(index);
        if self.values_of(node).len() == self.capacity {
            // Full: the upper half of its values moves to a new node after it.
            let full = self.values_of(node).clone();
            let added = self.create(full[self.half..].to_vec());
            let after = self.nodes.next(node);
            self.nodes.set_next(added, after);
            self.nodes.set_next(node, added);
            self.store(node, full[..self.half].to_vec());
            if i > self.half {
                node = added;
                i -= self.half;
                self.nodes.pointer("cur", node);
            }
        }
        let mut values = self.values_of(node).clone();
        values.insert(i, value);
        self.store(node, values);
        self.size += 1;
        self.nodes.drop("cur");
    }

    /// Take out the value at position `index`. A node left less than half full borrows a value from
    /// the next node, or, if that one has none to spare, takes all of its values and frees it.
    fn remove(&mut self, index: usize) -> i64 {
        self.t.set("index", index);
        let (before, node, i) = self.find(index);
        let mut values = self.values_of(node).clone();
        let value = values.remove(i);
        self.store(node, values.clone());
        self.size -= 1;
        let following = self.nodes.next(node);
        match following {
            Some(following) if values.len() < self.half => {
                let more = self.values_of(following).clone();
                if more.len() > self.half {
                    // Borrow: the next node's first value moves to the end of this one.
                    values.push(more[0]);
                    self.store(node, values);
                    self.store(following, more[1..].to_vec());
                } else {
                    // Merge: both fit in one node.
                    values.extend_from_slice(&more);
                    self.store(node, values);
                    let after = self.nodes.next(following);
                    self.nodes.set_next(node, after);
                    self.nodes.free(following);
                }
            }
            _ if values.is_empty() => {
                // The last node is empty: unlink it.
                match before {
                    None => {
                        self.head = None;
                        self.nodes.pointer("head", self.head);
                    }
                    Some(before) => self.nodes.set_next(before, None),
                }
                self.nodes.free(node);
            }
            _ => {}
        }
        self.nodes.drop("cur");
        value
    }

    /// The value at position `index`: skip whole nodes, then look inside one.
    fn get(&mut self, index: usize) -> i64 {
        self.t.set("index", index);
        let (_, node, i) = self.find(index);
        let value = self.values_of(node)[i];
        self.nodes.drop("cur");
        value
    }

    fn values_of(&self, node: Node) -> &Vec<i64> {
        &self.values[node.id()]
    }

    /// A new node holding `values`, not yet linked in.
    fn create(&mut self, values: Vec<i64>) -> Node {
        let node = self.nodes.create(values.len());
        self.nodes.note(node, spell(&values));
        self.values.push(values);
        node
    }

    /// Replace the values `node` holds, and its count.
    fn store(&mut self, node: Node, values: Vec<i64>) {
        self.nodes.set_value(node, values.len());
        self.nodes.note(node, spell(&values));
        self.values[node.id()] = values;
    }

    /// The node that holds position `index`, the node before it, and the position inside it.
    ///
    /// Whole nodes are skipped by their counts: no value in them is read. An index equal to the
    /// size finds the end of the last node.
    fn find(&mut self, mut index: usize) -> (Option<Node>, Node, usize) {
        let mut before: Option<Node> = None;
        let mut node = self.head.unwrap();
        self.nodes.pointer("cur", node);
        let mut count = self.nodes.value(node) as usize;
        while index > count || (index == count && self.nodes.next(node).is_some()) {
            index -= count;
            before = Some(node);
            node = self.nodes.next(node).unwrap();
            self.nodes.pointer("cur", node);
            self.t.set("index", index);
            count = self.nodes.value(node) as usize;
        }
        (before, node, index)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut items = UnrolledLinkedList::new(t, input["capacity"].as_usize());
    t.set("size", 0);
    for operation in input["operations"].as_array() {
        let name = operation[0].as_str();
        if name == "append" {
            items.insert(items.size, operation[1].as_i64());
        } else if name == "insert" {
            let index = operation[1].as_usize().min(items.size);
            items.insert(index, operation[2].as_i64());
        } else if name == "remove" {
            if operation[1].as_usize() < items.size {
                items.remove(operation[1].as_usize());
            }
        } else if operation[1].as_usize() < items.size {
            let position = operation[1].as_usize();
            let value = items.get(position);
            t.note(format!("Position {position} holds {value}"));
        }
        t.set("size", items.size);
    }
}
