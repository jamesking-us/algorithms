//! Generational garbage collection: most objects die young, so new objects go into a small nursery
//! that is collected often and cheaply. A minor collection traces only the young objects, starting from
//! the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
//! object that survives a second time into the old generation, which a minor collection never examines.
//! The remembered set lists the old objects that point to young ones: the write barrier adds an old
//! object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
//! young object reachable only from an old one is freed while still in use.

use std::collections::{BTreeMap, BTreeSet};

use algoviz::prelude::*;

const NURSERY: usize = 0; // rows of the young generation table
const SURVIVOR: usize = 1;
const ROOTS: usize = 0; // the graph node that stands for the roots

struct Heap {
    t: Tracer,
    size: usize,
    barrier: bool,
    graph: TracedGraph,
    young: TracedGrid,
    old: TracedSymbolList,
    remembered: TracedSymbolQueue,
    names: Vec<String>,              // by graph node
    number: BTreeMap<String, usize>, // by name
    place: Vec<&'static str>,        // "nursery", "survivor", "old" or "freed", by node
    refs: Vec<Vec<usize>>,           // the objects each one points to, in the order stored
    recorded: Vec<usize>,            // the old objects in the remembered set
    nursery: Vec<usize>,
    survivors: Vec<usize>,
    collections: i64,
    explained: BTreeSet<String>,
}

impl Heap {
    fn new(size: usize, barrier: bool, t: &Tracer) -> Heap {
        let mut graph = t.empty_graph("heap", true);
        graph.add_node("roots");
        let slots: Vec<String> = (0..size).map(|k| k.to_string()).collect();
        Heap {
            t: t.clone(),
            size,
            barrier,
            graph,
            young: t.table("young generation", &["nursery", "survivor"], &slots),
            old: t.symbol_list("old generation"),
            remembered: t.symbol_queue("remembered set"),
            names: vec!["roots".to_string()],
            number: BTreeMap::new(),
            place: vec!["roots"],
            refs: vec![Vec::new()],
            recorded: Vec::new(),
            nursery: Vec::new(),
            survivors: Vec::new(),
            collections: 0,
            explained: BTreeSet::new(),
        }
    }

    fn old_objects(&self) -> usize {
        self.place.iter().filter(|&&p| p == "old").count()
    }

    fn number(&self, name: &str) -> usize {
        self.number[name]
    }

    fn place(&self, node: usize) -> &'static str {
        self.place[node]
    }

    fn name(&self, node: usize) -> &str {
        &self.names[node]
    }

    fn young_object(&self, node: usize) -> bool {
        self.place(node) == "nursery" || self.place(node) == "survivor"
    }

    fn explain(&mut self, key: &str, text: &str) {
        if self.explained.insert(key.to_string()) {
            self.t.note(text);
        }
    }

    fn allocate(&mut self, name: &str) {
        if self.nursery.len() == self.size {
            self.explain(
                "full",
                &format!("The nursery is full: a minor collection runs before {name} can be allocated"),
            );
            self.minor();
        }
        let node = self.graph.add_node(name);
        self.names.push(name.to_string());
        self.number.insert(name.to_string(), node);
        self.place.push("nursery");
        self.refs.push(Vec::new());
        self.young.set_text(NURSERY, self.nursery.len(), name);
        self.nursery.push(node);
        self.graph.mark_node(node, "frontier");
    }

    /// Store a pointer to `target` in `source`. The write barrier runs on every such store.
    fn link(&mut self, source: usize, target: usize) {
        if self.refs[source].contains(&target) {
            return;
        }
        self.refs[source].push(target);
        self.graph.add_edge(source, target);
        if source != ROOTS && self.place(source) == "old" && self.young_object(target) {
            let from = self.name(source).to_string();
            let to = self.name(target).to_string();
            if !self.barrier {
                self.explain(
                    "no barrier",
                    &format!(
                        "{from} is old and {to} young, but there is no write barrier: nothing records this pointer"
                    ),
                );
            } else if !self.recorded.contains(&source) {
                self.recorded.push(source);
                self.remembered.push(&from);
                self.explain(
                    "barrier",
                    &format!(
                        "{from} is old and now points to the young {to}: the write barrier puts {from} in the remembered set"
                    ),
                );
            }
        }
    }

    fn unlink(&mut self, source: usize, target: usize) {
        if let Some(k) = self.refs[source].iter().position(|&x| x == target) {
            self.refs[source].remove(k);
            self.graph.remove_edge(source, target);
        }
    }

    /// Reach a young object that has not been reached yet.
    fn reach(&self, node: usize, reached: &mut Vec<usize>) {
        if self.young_object(node) && !reached.contains(&node) {
            reached.push(node);
            self.graph.mark_node(node, "visited");
        }
    }

    /// Trace the young objects from the roots and the remembered set, keep the survivors, free the rest.
    fn minor(&mut self) {
        self.collections += 1;
        self.t.set("minor collections", self.collections);
        let mut reached = Vec::new();
        for target in self.graph.neighbors(ROOTS) {
            self.reach(target, &mut reached);
        }
        let mut kept = Vec::new(); // remembered objects, scanned as if they were roots
        while !self.remembered.is_empty() {
            let name = self.remembered.pop();
            let node = self.number(&name);
            kept.push(node);
            self.explain(
                "scan",
                &format!(
                    "{} is in the remembered set: the collector follows its pointers as if it were a root, without \
                     tracing the rest of the old generation",
                    self.name(node)
                ),
            );
            for target in self.graph.neighbors(node) {
                self.reach(target, &mut reached);
            }
        }
        let mut scanned = 0; // the reached objects are the work list
        while scanned < reached.len() {
            for target in self.graph.neighbors(reached[scanned]) {
                self.reach(target, &mut reached);
            }
            scanned += 1;
        }
        let mut promoted = Vec::new();
        let mut survivors = Vec::new();
        for &node in &reached {
            if self.place(node) == "survivor" {
                self.place[node] = "old";
                let name = self.name(node).to_string();
                self.old.append(&name);
                self.graph.mark_node(node, "done");
                promoted.push(node);
                self.explain(
                    "promote",
                    &format!(
                        "{name} has survived a second collection: it is promoted to the old generation and no minor \
                         collection will look at it again"
                    ),
                );
            } else {
                survivors.push(node);
            }
        }
        let dead: Vec<usize> =
            self.nursery.iter().chain(&self.survivors).copied().filter(|node| !reached.contains(node)).collect();
        for &node in &dead {
            self.place[node] = "freed";
            self.graph.mark_node(node, "rejected");
            for target in self.refs[node].clone() {
                self.unlink(node, target);
            }
        }
        for k in 0..self.nursery.len() {
            self.young.clear(NURSERY, k);
        }
        for k in 0..self.survivors.len() {
            self.young.clear(SURVIVOR, k);
        }
        for (k, &node) in survivors.iter().enumerate() {
            self.place[node] = "survivor";
            let name = self.name(node).to_string();
            self.young.set_text(SURVIVOR, k, &name);
            self.graph.mark_node(node, "frontier");
        }
        self.nursery.clear();
        self.survivors = survivors;
        self.recorded.clear();
        for node in kept.into_iter().chain(promoted.iter().copied()) {
            // old objects that still point into the young generation stay remembered
            let points_young = self.refs[node].iter().any(|&target| self.young_object(target));
            if !self.recorded.contains(&node) && points_young {
                self.recorded.push(node);
                let name = self.name(node).to_string();
                self.remembered.push(&name);
            }
        }
        for node in 1..self.names.len() {
            for &target in &self.refs[node] {
                if self.place(node) == "old" && dead.contains(&target) {
                    self.graph.mark_edge(node, target, "rejected");
                    self.t.note(format!(
                        "{} still points to {}, which has just been freed: no root or remembered object led the \
                         collector to it",
                        self.name(node),
                        self.name(target)
                    ));
                }
            }
        }
        self.t.set(
            "last collection",
            format!("traced {}, freed {}, promoted {}", reached.len(), dead.len(), promoted.len()),
        );
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Young");
    t.legend("visited", "Reached");
    t.legend("done", "Old");
    t.legend("rejected", "Freed");
    let mut heap = Heap::new(input["nursery"].as_usize(), input["barrier"].as_bool(), t);
    for op in input["ops"].as_array() {
        let kind = op[0].as_str();
        if kind == "new" {
            t.set("program", format!("new {}", op[1].as_str()));
            heap.allocate(op[1].as_str());
        } else if kind == "minor" {
            t.set("program", "collect");
            heap.minor();
        } else {
            let from_roots = kind == "root" || kind == "drop";
            let source = if from_roots { ROOTS } else { heap.number(op[1].as_str()) };
            let target = heap.number(op[op.len() - 1].as_str());
            if heap.place(source) == "freed" || heap.place(target) == "freed" {
                continue; // a real program cannot name an object it cannot reach; a script can, so skip it
            }
            if source == ROOTS {
                t.set("program", format!("{kind} {}", op[1].as_str()));
            } else {
                t.set("program", format!("{kind} {} -> {}", op[1].as_str(), op[2].as_str()));
            }
            if kind == "root" || kind == "link" {
                heap.link(source, target);
            } else {
                heap.unlink(source, target);
            }
        }
    }
    t.set("program", Json::Null);
    let old = heap.old_objects();
    t.note(format!(
        "After {} minor collections the old generation holds {old} {}",
        heap.collections,
        if old == 1 { "object" } else { "objects" }
    ));
}
