//! Tri-colour incremental marking: the collector marks a few objects at a time while the program
//! (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
//! fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
//! a white object behind a black one, where the collector would never look.

use std::collections::{BTreeMap, VecDeque};

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum Colour {
    White,
    Grey,
    Black,
}

/// An object graph, its roots and the collector's colours, with the grey objects in a worklist.
struct Collector {
    t: Tracer,
    barrier: String, // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
    objects: TracedNodes,
    grey: TracedText,
    all: Vec<Node>, // every object, in order of allocation
    named: BTreeMap<String, Node>,
    name: Vec<String>,
    fields: Vec<Vec<String>>, // each object's fields, in order of first use
    colour: Vec<Colour>,
    roots: Vec<Node>,
    pending: VecDeque<Node>, // the grey worklist, first in first out
}

impl Collector {
    fn new(t: &Tracer, barrier: &str) -> Collector {
        Collector {
            t: t.clone(),
            barrier: barrier.to_string(),
            objects: t.nodes("heap", "tree"),
            grey: t.text("grey worklist", ""),
            all: Vec::new(),
            named: BTreeMap::new(),
            name: Vec::new(),
            fields: Vec::new(),
            colour: Vec::new(),
            roots: Vec::new(),
            pending: VecDeque::new(),
        }
    }

    fn allocate(&mut self, name: &str) -> Node {
        let obj = self.objects.create_labelled(0, name);
        self.all.push(obj);
        self.named.insert(name.to_string(), obj);
        self.name.push(name.to_string());
        self.fields.push(Vec::new());
        self.colour.push(Colour::White);
        obj
    }

    fn link(&mut self, holder: Node, field: &str, target: Option<Node>) {
        let fields = &mut self.fields[holder.id()];
        if !fields.iter().any(|f| f == field) {
            fields.push(field.to_string());
        }
        self.objects.set_child(holder, field, target);
    }

    /// Turn a white object grey: it is reachable, and its fields still need scanning.
    fn shade(&mut self, obj: Option<Node>) {
        let Some(obj) = obj else {
            return;
        };
        if self.colour[obj.id()] != Colour::White {
            return;
        }
        self.colour[obj.id()] = Colour::Grey;
        self.objects.mark(obj, "frontier");
        self.pending.push_back(obj);
        self.grey.append(&self.name[obj.id()]);
    }

    /// Marking begins: every object a root refers to is grey, everything else white.
    fn start(&mut self) {
        for root in self.roots.clone() {
            self.shade(Some(root));
        }
    }

    /// One increment of marking: scan up to `budget` grey objects. Return how many were scanned.
    fn step(&mut self, budget: i64) -> i64 {
        self.t.enter("collector", &[("budget", budget.into())]);
        let mut scanned = 0;
        while scanned < budget && !self.pending.is_empty() {
            let obj = self.pending.pop_front().unwrap();
            self.grey.remove(0, 1);
            for field in self.fields[obj.id()].clone() {
                let target = self.objects.child(obj, &field);
                self.shade(target);
            }
            self.colour[obj.id()] = Colour::Black;
            self.objects.mark(obj, "visited");
            scanned += 1;
        }
        self.t.exit();
        scanned
    }

    /// The mutator runs `holder.field = target` while marking is under way, through the write barrier.
    fn write(&mut self, holder: Node, field: &str, target: Option<Node>) {
        let shown = match target {
            None => "null".to_string(),
            Some(target) => self.name[target.id()].clone(),
        };
        self.t.enter("mutator", &[("write", format!("{}.{field} = {shown}", self.name[holder.id()]).into())]);
        if self.barrier == "insertion" {
            self.shade(target); // Dijkstra: never let a black object point to a white one
        } else if self.barrier == "deletion" {
            let old = self.objects.child(holder, field);
            self.shade(old); // Yuasa: whatever was reachable when marking began stays so
        }
        self.link(holder, field, target);
        if let Some(target) = target
            && self.colour[holder.id()] == Colour::Black
            && self.colour[target.id()] == Colour::White
        {
            self.t.note(format!(
                "Black {} now points to white {}, and the collector never scans a black object again",
                self.name[holder.id()],
                self.name[target.id()]
            ));
        }
        self.t.exit();
    }

    /// Scan the remaining grey objects, then sweep: free every white object and turn black ones
    /// white for the next collection. Return the names of the objects freed.
    fn finish(&mut self) -> Vec<String> {
        while !self.pending.is_empty() {
            self.step(self.pending.len() as i64);
        }
        self.t.note("No grey objects are left, so marking is over. Sweep: free every object that is still white");
        let live = self.reachable();
        let mut freed = Vec::new();
        for obj in self.all.clone() {
            if self.colour[obj.id()] == Colour::White {
                if live[obj.id()] {
                    let holder = self.holder_of(obj, &live);
                    self.t.note(format!(
                        "{} is still white, so it is freed, but {} points to it: the program is left holding a dangling pointer",
                        self.name[obj.id()],
                        self.name[holder.id()]
                    ));
                }
                self.objects.mark(obj, "rejected");
                self.objects.free(obj);
                freed.push(self.name[obj.id()].clone());
            } else {
                self.colour[obj.id()] = Colour::White;
                self.objects.mark(obj, "idle");
            }
        }
        freed
    }

    fn add_root(&mut self, variable: &str, name: &str) {
        self.roots.push(self.named[name]);
        self.objects.pointer(variable, self.named[name]);
    }

    fn named(&self, name: &str) -> Node {
        self.named[name]
    }

    /// Which objects the program can still reach from its roots, untraced.
    fn reachable(&self) -> Vec<bool> {
        let mut seen = vec![false; self.all.len()];
        let mut pending = self.roots.clone();
        while let Some(obj) = pending.pop() {
            if seen[obj.id()] {
                continue;
            }
            seen[obj.id()] = true;
            for field in &self.fields[obj.id()] {
                if let Some(target) = self.objects.child(obj, field) {
                    pending.push(target);
                }
            }
        }
        seen
    }

    /// The first reachable object, in allocation order, with a field that points to `obj`.
    fn holder_of(&self, obj: Node, live: &[bool]) -> Node {
        for &holder in &self.all {
            if live[holder.id()] {
                for field in &self.fields[holder.id()] {
                    if self.objects.child(holder, field) == Some(obj) {
                        return holder;
                    }
                }
            }
        }
        obj
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Grey");
    t.legend("visited", "Black");
    t.legend("rejected", "White: garbage");
    let mut gc = Collector::new(t, input["barrier"].as_str());
    for name in input["objects"].as_array() {
        gc.allocate(name.as_str());
    }
    for field in input["fields"].as_array() {
        let holder = gc.named(field[0].as_str());
        let target = gc.named(field[2].as_str());
        gc.link(holder, field[1].as_str(), Some(target));
    }
    for root in input["roots"].as_array() {
        gc.add_root(root[0].as_str(), root[1].as_str());
    }
    t.set("write barrier", input["barrier"].as_str());
    gc.start();
    for step in input["steps"].as_array() {
        let kind = step[0].as_str();
        if kind == "mark" {
            gc.step(step[1].as_i64());
        } else if kind == "write" {
            let target = if step[3].is_null() { None } else { Some(gc.named(step[3].as_str())) };
            let holder = gc.named(step[1].as_str());
            gc.write(holder, step[2].as_str(), target);
        }
    }
    let freed = gc.finish();
    t.set("freed", freed.len());
}
