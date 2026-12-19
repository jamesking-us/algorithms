//! Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
//! to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
//! to. Each copy leaves a forwarding address behind, so an object is copied once however many
//! pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.

use std::collections::BTreeMap;

use algoviz::prelude::*;

const NULL: i64 = -1; // a pointer to nothing

/// Two semispaces of words. An object is a header word holding its number of pointer fields,
/// followed by the fields, each the address of another object in the same space or NULL.
struct Cheney {
    from_space: TracedArray,
    to_space: TracedArray,
    roots: TracedArray,
    name_at: BTreeMap<i64, String>,
    forwarded: Vec<bool>, // the tag that tells a forwarding address from a header
    free: i64,            // the next free word in to-space
}

/// Lay the objects out one after another and turn the names in their fields into addresses.
fn layout(objects: &Json, address: &mut BTreeMap<String, i64>) -> Vec<i64> {
    let mut at = 0;
    for object in objects.as_array() {
        address.insert(object[0].as_str().to_string(), at);
        at += 1 + object[1].len() as i64;
    }
    let mut words = Vec::new();
    for object in objects.as_array() {
        words.push(object[1].len() as i64);
        for target in object[1].as_array() {
            words.push(if target.is_null() { NULL } else { address[target.as_str()] });
        }
    }
    words
}

fn root_addresses(roots: &Json, address: &BTreeMap<String, i64>) -> Vec<i64> {
    let mut addresses = Vec::new();
    for name in roots.as_array() {
        addresses.push(if name.is_null() { NULL } else { address[name.as_str()] });
    }
    addresses
}

impl Cheney {
    fn new(t: &Tracer, objects: &Json, roots: &Json) -> Cheney {
        let mut address = BTreeMap::new(); // where each object starts in from-space
        let from_space = t.array("from-space", layout(objects, &mut address));
        let to_space = t.array("to-space", vec![0; from_space.size()]);
        let roots = t.array("roots", root_addresses(roots, &address));
        let mut name_at = BTreeMap::new();
        for object in objects.as_array() {
            let name = object[0].as_str();
            let at = address[name];
            name_at.insert(at, name.to_string());
            from_space.range(name, at, at + object[1].len() as i64);
        }
        to_space.extent(0, from_space.size());
        let forwarded = vec![false; from_space.size()];
        Cheney { from_space, to_space, roots, name_at, forwarded, free: 0 }
    }

    /// Evacuate everything reachable into to-space. Return the number of words copied.
    fn collect(&mut self) -> i64 {
        for i in 0..self.roots.size() {
            let root = self.roots.get(i);
            if root != NULL {
                let moved = self.forward(root);
                self.roots.set(i, moved);
            }
        }
        let mut scan = 0;
        self.to_space.pointer("scan", scan);
        while scan < self.free {
            // Between scan and free lie copied objects whose fields still point into from-space.
            let fields = self.to_space.get(scan);
            for k in 1..=fields {
                let target = self.to_space.get(scan + k);
                if target != NULL {
                    let moved = self.forward(target);
                    self.to_space.set(scan + k, moved);
                }
            }
            for k in 0..=fields {
                self.to_space.mark(scan + k, "visited");
            }
            scan += fields + 1;
            self.to_space.pointer("scan", scan);
        }
        self.free
    }

    /// The to-space address of the object at from-space address p, copying it if this is the first visit.
    fn forward(&mut self, p: i64) -> i64 {
        if self.forwarded[p as usize] {
            return self.from_space.get(p); // copied already: its header now holds the new address
        }
        let next = self.free;
        let fields = self.from_space.get(p);
        self.to_space.set(next, fields);
        for k in 1..=fields {
            let word = self.from_space.get(p + k);
            self.to_space.set(next + k, word);
        }
        self.free = next + fields + 1;
        self.to_space.pointer("free", self.free);
        self.to_space.range(&self.name_at[&p], next, next + fields);
        for k in 0..=fields {
            self.to_space.mark(next + k, "frontier");
        }
        self.from_space.set(p, next); // leave the forwarding address in the old header
        self.forwarded[p as usize] = true;
        self.from_space.mark(p, "done");
        next
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Copied, fields not yet scanned");
    t.legend("visited", "Copied and scanned");
    t.legend("done", "Forwarding address");
    let mut heap = Cheney::new(t, &input["objects"], &input["roots"]);
    let size = heap.from_space.size() as i64;
    let copied = heap.collect();
    t.set("copied", format!("{copied} of {size} words"));
    t.note(format!(
        "Every reachable object is in to-space; the other {} words of from-space were garbage. The spaces now swap roles",
        size - copied
    ));
    heap.from_space.extent(0, size);
}
