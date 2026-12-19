//! A persistent linked list: an update never changes a node. It copies the nodes from the head
//! down to the change and shares everything after it, so every earlier version stays intact.

use algoviz::prelude::*;

const REST: &str = "rest"; // the link from a node to the rest of its list

/// How many nodes come before position `index`, and so must be copied.
fn copying(index: usize) -> String {
    match index {
        0 => "no node before it, so nothing to copy".to_string(),
        1 => "copy the node before it".to_string(),
        _ => format!("copy the {index} nodes before it"),
    }
}

/// The first and last copies made, and the old node at the position where copying stopped.
struct Prefix {
    first: Option<Node>,
    last: Option<Node>,
    old: Option<Node>,
}

/// Every version of a list of integers. A version is nothing but the node it starts at.
///
/// Nodes are never changed once they are linked into a version. Setting, inserting or removing
/// at position i copies the i nodes before it and links the last copy to nodes that are
/// already there, which the new version then shares with the old one.
struct PersistentList {
    t: Tracer,
    nodes: TracedNodes,
    heads: Vec<Option<Node>>,
    marked: Vec<Node>, // nodes the last operation marked
}

impl PersistentList {
    fn new(t: &Tracer, values: &[i64]) -> PersistentList {
        let mut lists =
            PersistentList { t: t.clone(), nodes: t.nodes("versions", "tree"), heads: Vec::new(), marked: Vec::new() };
        t.legend("frontier", "New copy");
        t.legend("tree", "Shared");
        let mut head: Option<Node> = None;
        for &value in values.iter().rev() {
            // build from the back
            let node = lists.nodes.create(value);
            if let Some(head) = head {
                lists.nodes.set_child(node, REST, head);
            }
            head = Some(node);
        }
        lists.add_version(head);
        lists
    }

    /// The number of versions.
    fn count(&self) -> usize {
        self.heads.len()
    }

    /// The number of nodes in a version, untraced.
    fn length(&self, version: usize) -> usize {
        self.values(version).len()
    }

    /// A new version with position `index` holding `value`. Returns its number, if it was made.
    fn set(&mut self, version: usize, index: usize, value: i64) -> Option<usize> {
        if index >= self.length(version) {
            self.t.note(format!("v{version} has no position {index}"));
            return None;
        }
        self.t.note(format!("Set position {index} of v{version} to {value}: {}", copying(index)));
        let mut prefix = self.copy_prefix(version, index);
        let fresh = self.nodes.create(value);
        self.mark(fresh, "frontier");
        match prefix.last {
            None => prefix.first = Some(fresh),
            Some(last) => self.nodes.set_child(last, REST, fresh),
        }
        let rest = self.nodes.child(prefix.old.unwrap(), REST);
        let head = self.join(prefix.first, Some(fresh), rest);
        Some(self.add_version(head))
    }

    /// A new version with `value` inserted before position `index`. Returns its number, if it was made.
    fn insert(&mut self, version: usize, index: usize, value: i64) -> Option<usize> {
        if index > self.length(version) {
            self.t.note(format!("v{version} has no position {index}"));
            return None;
        }
        self.t.note(format!("Insert {value} at position {index} of v{version}: {}", copying(index)));
        let mut prefix = self.copy_prefix(version, index);
        let fresh = self.nodes.create(value);
        self.mark(fresh, "frontier");
        match prefix.last {
            None => prefix.first = Some(fresh),
            Some(last) => self.nodes.set_child(last, REST, fresh),
        }
        let head = self.join(prefix.first, Some(fresh), prefix.old);
        Some(self.add_version(head))
    }

    /// A new version without position `index`. Returns its number, if it was made.
    fn remove(&mut self, version: usize, index: usize) -> Option<usize> {
        if index >= self.length(version) {
            self.t.note(format!("v{version} has no position {index}"));
            return None;
        }
        self.t.note(format!("Remove position {index} of v{version}: {}", copying(index)));
        let prefix = self.copy_prefix(version, index);
        let rest = self.nodes.child(prefix.old.unwrap(), REST);
        let head = self.join(prefix.first, prefix.last, rest);
        Some(self.add_version(head))
    }

    /// The value at position `index` of a version: a walk from that version's first node.
    fn get(&mut self, version: usize, index: usize) -> Option<i64> {
        self.clear_marks();
        let mut node = self.heads[version];
        self.nodes.pointer("cur", node);
        for _ in 0..index {
            let Some(n) = node else {
                break;
            };
            node = self.nodes.child(n, REST);
            self.nodes.pointer("cur", node);
        }
        let Some(node) = node else {
            self.nodes.drop("cur");
            self.t.note(format!("v{version} has no position {index}"));
            return None;
        };
        let value = self.nodes.value(node);
        self.mark(node, "path");
        self.nodes.drop("cur");
        self.t.note(format!("Position {index} of v{version} holds {value}"));
        Some(value)
    }

    /// A version's values from the front, untraced.
    fn values(&self, version: usize) -> Vec<i64> {
        let mut found = Vec::new();
        let mut node = self.heads[version];
        while let Some(n) = node {
            found.push(self.nodes.peek(n));
            node = self.nodes.child(n, REST);
        }
        found
    }

    /// Copy the first `index` nodes of a version, linked in the same order.
    fn copy_prefix(&mut self, version: usize, index: usize) -> Prefix {
        self.clear_marks();
        let mut first: Option<Node> = None;
        let mut last: Option<Node> = None;
        let mut old = self.heads[version];
        self.nodes.pointer("old", old);
        for _ in 0..index {
            let o = old.unwrap();
            let value = self.nodes.value(o);
            let copy = self.nodes.create(value);
            self.mark(copy, "frontier");
            match last {
                None => first = Some(copy),
                Some(last) => self.nodes.set_child(last, REST, copy),
            }
            last = Some(copy);
            old = self.nodes.child(o, REST);
            self.nodes.pointer("old", old);
        }
        Prefix { first, last, old }
    }

    /// Link the copied nodes to `rest`, which the new version shares. Returns its first node.
    fn join(&mut self, first: Option<Node>, last: Option<Node>, rest: Option<Node>) -> Option<Node> {
        self.nodes.drop("old");
        if let Some(rest) = rest {
            self.mark(rest, "tree");
        }
        let Some(last) = last else {
            return rest;
        };
        if let Some(rest) = rest {
            self.nodes.set_child(last, REST, rest);
        }
        first
    }

    fn add_version(&mut self, head: Option<Node>) -> usize {
        let number = self.count();
        self.heads.push(head);
        if let Some(head) = head {
            // Name the versions that start at this node beside it.
            let names: Vec<String> =
                (0..self.heads.len()).filter(|&v| self.heads[v] == Some(head)).map(|v| format!("v{v}")).collect();
            self.nodes.note(head, names.join(" "));
        }
        let shown: Vec<String> = self.values(number).iter().map(|value| value.to_string()).collect();
        let shown = if shown.is_empty() { "empty".to_string() } else { shown.join(" ") };
        self.t.set(format!("v{number}"), shown);
        number
    }

    fn mark(&mut self, node: Node, state: &str) {
        self.nodes.mark(node, state);
        self.marked.push(node);
    }

    fn clear_marks(&mut self) {
        for &node in &self.marked {
            self.nodes.mark(node, "idle");
        }
        self.marked.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["values"].as_i64_vec();
    let mut lists = PersistentList::new(t, &values);
    for operation in input["operations"].as_array() {
        let name = operation[0].as_str();
        let version = operation[1].as_usize();
        if version >= lists.count() {
            t.note(format!("There is no v{version}"));
        } else if name == "set" {
            lists.set(version, operation[2].as_usize(), operation[3].as_i64());
        } else if name == "insert" {
            lists.insert(version, operation[2].as_usize(), operation[3].as_i64());
        } else if name == "remove" {
            lists.remove(version, operation[2].as_usize());
        } else if name == "push_front" {
            lists.insert(version, 0, operation[2].as_i64());
        } else if name == "pop_front" {
            lists.remove(version, 0);
        } else if name == "get" {
            lists.get(version, operation[2].as_usize());
        }
    }
}
