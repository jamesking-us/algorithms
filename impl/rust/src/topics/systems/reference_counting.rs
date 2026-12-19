//! Reference counting: every object counts the references to it. Storing a reference adds one,
//! overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
//! once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.

use std::collections::{BTreeMap, BTreeSet};

use algoviz::prelude::*;

/// Objects with named fields, and the program's variables that refer to them.
struct Heap {
    t: Tracer,
    objects: TracedNodes,
    live: Vec<Node>,               // allocated objects, in order of creation
    named: BTreeMap<String, Node>, // the same, by name
    name: Vec<String>,             // node id -> name
    count: Vec<i64>,               // node id -> reference count
    fields: Vec<Vec<String>>,      // node id -> its fields, in order of first use
    weak: Vec<BTreeSet<String>>,   // node id -> the fields that hold a weak reference
    variables: BTreeMap<String, Option<Node>>,
    order: Vec<String>, // variable names in order of first use
}

impl Heap {
    fn new(t: &Tracer) -> Heap {
        Heap {
            t: t.clone(),
            objects: t.nodes("heap", "tree"),
            live: Vec::new(),
            named: BTreeMap::new(),
            name: Vec::new(),
            count: Vec::new(),
            fields: Vec::new(),
            weak: Vec::new(),
            variables: BTreeMap::new(),
            order: Vec::new(),
        }
    }

    /// A new object. Its count is 0 until something refers to it.
    fn allocate(&mut self, name: &str) -> Node {
        let obj = self.objects.create_labelled(0, name);
        self.live.push(obj);
        self.named.insert(name.to_string(), obj);
        self.name.push(name.to_string());
        self.count.push(0);
        self.fields.push(Vec::new());
        self.weak.push(BTreeSet::new());
        obj
    }

    fn retain(&mut self, obj: Option<Node>) {
        let Some(obj) = obj else {
            return;
        };
        self.count[obj.id()] += 1;
        self.objects.note(obj, format!("rc={}", self.count[obj.id()]));
    }

    /// Take one reference away. At 0 the object is garbage: free it now.
    fn release(&mut self, obj: Option<Node>) {
        let Some(obj) = obj else {
            return;
        };
        self.count[obj.id()] -= 1;
        self.objects.note(obj, format!("rc={}", self.count[obj.id()]));
        if self.count[obj.id()] == 0 {
            self.free(obj);
        }
    }

    /// Release every strong reference the object holds, which may free more objects, then the object.
    fn free(&mut self, obj: Node) {
        self.t.enter("free", &[("object", self.name[obj.id()].as_str().into())]);
        for field in self.fields[obj.id()].clone() {
            let target = self.objects.child(obj, &field);
            if target.is_some() && !self.weak[obj.id()].contains(&field) {
                self.objects.set_child(obj, &field, None);
                self.release(target);
            }
        }
        self.clear_weak_references_to(obj);
        self.objects.free(obj);
        let k = self.live.iter().position(|&o| o == obj).unwrap();
        self.live.remove(k);
        self.named.remove(&self.name[obj.id()]);
        self.t.exit();
    }

    /// A weak reference does not keep its target alive; when the target goes, it becomes null.
    fn clear_weak_references_to(&mut self, obj: Node) {
        for holder in self.live.clone() {
            for field in self.fields[holder.id()].clone() {
                if self.weak[holder.id()].contains(&field) && self.objects.child(holder, &field) == Some(obj) {
                    self.objects.set_child(holder, &field, None);
                }
            }
        }
    }

    /// variable = obj. Count the new reference before dropping the old one, so that x = x is safe.
    fn assign(&mut self, variable: &str, obj: Option<Node>) {
        if !self.variables.contains_key(variable) {
            self.order.push(variable.to_string());
            self.variables.insert(variable.to_string(), None);
        }
        let old = self.variables[variable];
        self.retain(obj);
        self.variables.insert(variable.to_string(), obj);
        self.objects.pointer(variable, obj);
        self.release(old);
    }

    /// holder.field = obj. A weak reference is stored without counting it.
    fn store(&mut self, holder: Node, field: &str, obj: Option<Node>, weak: bool) {
        let fields = &mut self.fields[holder.id()];
        if !fields.iter().any(|f| f == field) {
            fields.push(field.to_string());
        }
        let old = self.objects.child(holder, field);
        let was_weak = self.weak[holder.id()].contains(field);
        if weak {
            self.weak[holder.id()].insert(field.to_string());
        } else {
            self.weak[holder.id()].remove(field);
            self.retain(obj);
        }
        self.objects.set_child(holder, field, obj);
        if !was_weak {
            self.release(old);
        }
    }

    /// Objects still allocated that no variable can reach: a cycle keeps their counts up.
    fn leaked(&self) -> Vec<Node> {
        let mut reached = vec![false; self.count.len()];
        let mut pending = Vec::new();
        for variable in &self.order {
            if let Some(obj) = self.variables[variable] {
                pending.push(obj);
            }
        }
        while let Some(obj) = pending.pop() {
            if reached[obj.id()] {
                continue;
            }
            reached[obj.id()] = true;
            for field in &self.fields[obj.id()] {
                if let Some(target) = self.objects.child(obj, field) {
                    pending.push(target);
                }
            }
        }
        self.live.iter().copied().filter(|obj| !reached[obj.id()]).collect()
    }

    fn named(&self, name: &str) -> Node {
        self.named[name]
    }

    fn variable(&self, name: &str) -> Option<Node> {
        self.variables.get(name).copied().flatten()
    }

    fn name(&self, obj: Node) -> &str {
        &self.name[obj.id()]
    }
}

/// Carry out one step of the program.
fn execute(heap: &mut Heap, step: &Json) {
    let op = step[0].as_str();
    if op == "new" {
        // variable = new Name
        let obj = heap.allocate(step[2].as_str());
        heap.assign(step[1].as_str(), Some(obj));
    } else if op == "new_field" {
        // Holder.field = new Name
        let holder = heap.named(step[1].as_str());
        let obj = heap.allocate(step[3].as_str());
        heap.store(holder, step[2].as_str(), Some(obj), false);
    } else if op == "copy" {
        // variable = other variable
        let obj = heap.variable(step[2].as_str());
        heap.assign(step[1].as_str(), obj);
    } else if op == "drop" {
        // variable = null
        heap.assign(step[1].as_str(), None);
    } else if op == "store" || op == "weak" {
        // Holder.field = Target or null
        let target = if step[3].is_null() { None } else { Some(heap.named(step[3].as_str())) };
        let holder = heap.named(step[1].as_str());
        heap.store(holder, step[2].as_str(), target, op == "weak");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Leaked");
    let mut heap = Heap::new(t);
    for step in input["program"].as_array() {
        execute(&mut heap, step);
    }
    let lost = heap.leaked();
    for &obj in &lost {
        heap.objects.mark(obj, "rejected");
    }
    if !lost.is_empty() {
        let mut names = String::new();
        for &obj in &lost {
            if !names.is_empty() {
                names += ", ";
            }
            names += heap.name(obj);
        }
        t.note(format!(
            "No variable reaches {names}, yet their counts are not 0: a cycle among them holds them up, so they are never freed"
        ));
    }
    t.set("leaked", lost.len());
}
