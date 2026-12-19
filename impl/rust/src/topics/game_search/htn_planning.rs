//! Hierarchical task network planning in a small travel domain. The planner is given a task, not a
//! goal: travel(home, office). A compound task is decomposed by the first of its methods whose
//! precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
//! is applied to the state when its preconditions hold. If a later task cannot be done, the planner
//! backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
//! search over the same primitive actions, with no methods to guide it, looks for any sequence that
//! reaches the destination.

use std::collections::hash_map;
use std::collections::{HashMap, VecDeque};

use algoviz::prelude::*;

// The columns of the state table.
const AT: usize = 0;
const CASH: usize = 1;
const TICKET: usize = 2;
const METHODS: [&str; 3] = ["by taxi", "on foot", "by train"]; // tried in this order

/// A task: travel, walk, taxi or train between two places, or buy a ticket at a station (b unused).
#[derive(Clone, Copy)]
struct Task {
    kind: &'static str,
    a: usize,
    b: usize,
}

/// Where the traveller is, their cash, and whether they hold a ticket.
#[derive(Clone, Copy, PartialEq)]
struct State {
    at: usize,
    cash: i64,
    ticket: bool,
}

struct Domain {
    places: Vec<String>,
    stations: Vec<usize>,
    distance: Vec<Vec<i64>>,
    walk_limit: i64,
    taxi_base: i64,
    ticket_price: i64,
}

impl Domain {
    fn new(
        places: Vec<String>,
        stations: &[String],
        distance: Vec<Vec<i64>>,
        walk_limit: i64,
        taxi_base: i64,
        ticket_price: i64,
    ) -> Domain {
        let mut domain = Domain { places, stations: Vec::new(), distance, walk_limit, taxi_base, ticket_price };
        for s in stations {
            let station = domain.index_of(s);
            domain.stations.push(station);
        }
        domain
    }

    fn index_of(&self, place: &str) -> usize {
        self.places.iter().position(|p| p == place).unwrap()
    }

    fn dist(&self, a: usize, b: usize) -> i64 {
        self.distance[a][b]
    }

    fn fare(&self, a: usize, b: usize) -> i64 {
        self.taxi_base + self.dist(a, b)
    }

    fn nearest_station(&self, place: usize) -> usize {
        let mut best = self.stations[0];
        for &s in &self.stations {
            if self.dist(place, s) < self.dist(place, best) {
                best = s;
            }
        }
        best
    }

    fn is_station(&self, place: usize) -> bool {
        self.stations.contains(&place)
    }

    /// The state after a primitive action, or nothing if a precondition is false.
    fn apply(&self, action: &Task, state: &State) -> Option<State> {
        if action.kind == "walk" {
            if state.at != action.a || self.dist(action.a, action.b) > self.walk_limit {
                return None;
            }
            return Some(State { at: action.b, cash: state.cash, ticket: state.ticket });
        }
        if action.kind == "taxi" {
            if state.at != action.a || state.cash < self.fare(action.a, action.b) {
                return None;
            }
            return Some(State {
                at: action.b,
                cash: state.cash - self.fare(action.a, action.b),
                ticket: state.ticket,
            });
        }
        if action.kind == "buy" {
            if state.at != action.a || state.ticket || state.cash < self.ticket_price {
                return None;
            }
            return Some(State { at: state.at, cash: state.cash - self.ticket_price, ticket: true });
        }
        if state.at != action.a || !state.ticket || !self.is_station(action.a) || !self.is_station(action.b) {
            return None;
        }
        Some(State { at: action.b, cash: state.cash, ticket: false })
    }

    fn name(&self, task: &Task) -> String {
        if task.kind == "buy" {
            return format!("buy({})", self.places[task.a]);
        }
        format!("{}({},{})", task.kind, self.places[task.a], self.places[task.b])
    }

    /// The subtasks method m gives travel(x, y), or nothing if its precondition is false.
    fn method(&self, m: usize, task: &Task, state: &State) -> Option<Vec<Task>> {
        let (x, y) = (task.a, task.b);
        if m == 0 {
            // by taxi, if the fare can be paid
            if state.cash < self.fare(x, y) {
                return None;
            }
            return Some(vec![Task { kind: "taxi", a: x, b: y }]);
        }
        if m == 1 {
            // on foot, if it is close enough
            if self.dist(x, y) > self.walk_limit {
                return None;
            }
            return Some(vec![Task { kind: "walk", a: x, b: y }]);
        }
        let (sx, sy) = (self.nearest_station(x), self.nearest_station(y)); // by train, between different stations
        if sx == sy {
            return None;
        }
        let mut subtasks = Vec::new();
        if x != sx {
            subtasks.push(Task { kind: "travel", a: x, b: sx });
        }
        subtasks.push(Task { kind: "buy", a: sx, b: 0 });
        subtasks.push(Task { kind: "train", a: sx, b: sy });
        if sy != y {
            subtasks.push(Task { kind: "travel", a: sy, b: y });
        }
        Some(subtasks)
    }
}

/// A task in the decomposition tree: its node on screen and the entries built below it.
struct Entry {
    node: Node,
    children: Vec<usize>,
}

type Agenda = Vec<(Task, usize)>;

struct Planner<'a> {
    domain: &'a Domain,
    t: &'a Tracer,
    tree: TracedNodes,
    state_table: TracedGrid,
    plan: TracedSymbolStack,
    shown: Option<State>,
    entries: Vec<Entry>,
    decompositions: i64,
    root: usize,
}

impl<'a> Planner<'a> {
    fn new(domain: &'a Domain, t: &'a Tracer) -> Planner<'a> {
        let tree = t.nodes("decomposition", "tree");
        let state_table = t.table("state", &["now"], &["at", "cash", "ticket"]);
        let plan = t.symbol_stack("plan");
        Planner { domain, t, tree, state_table, plan, shown: None, entries: Vec::new(), decompositions: 0, root: 0 }
    }

    fn make_entry(&mut self, node: Node) -> usize {
        self.entries.push(Entry { node, children: Vec::new() });
        self.entries.len() - 1
    }

    /// Plan the tasks on the agenda in order, from `state`. Return the actions, or nothing.
    fn seek(&mut self, state: &State, agenda: &[(Task, usize)]) -> Option<Vec<Task>> {
        if agenda.is_empty() {
            return Some(Vec::new());
        }
        let domain = self.domain;
        let task = agenda[0].0;
        let entry = agenda[0].1;
        let rest = &agenda[1..];
        let node = self.entries[entry].node;
        self.show(state);
        self.count();
        if task.kind != "travel" {
            self.tree.mark(node, "active");
            let Some(after) = domain.apply(&task, state) else {
                self.tree.mark(node, "rejected");
                self.t.note(format!("{} cannot be done: a precondition is false", domain.name(&task)));
                return None;
            };
            self.plan.push(&domain.name(&task));
            self.tree.mark(node, "done");
            let Some(mut plan) = self.seek(&after, rest) else {
                self.plan.pop();
                self.show(state);
                return None;
            };
            plan.insert(0, task);
            return Some(plan);
        }
        self.discard(entry);
        self.tree.mark(node, "active");
        for (m, method_name) in METHODS.iter().enumerate() {
            let subtasks = domain.method(m, &task, state);
            let method = self.add(entry, &format!("m{}", m + 1), m + 1, method_name);
            let Some(subtasks) = subtasks else {
                self.tree.mark(self.entries[method].node, "rejected");
                continue;
            };
            self.tree.mark(self.entries[method].node, "frontier");
            let mut children: Agenda = Vec::new();
            for (k, subtask) in subtasks.iter().enumerate() {
                let child = self.add(method, &format!("s{}", k + 1), k + 1, &domain.name(subtask));
                children.push((*subtask, child));
            }
            children.extend(rest.iter().copied());
            if let Some(plan) = self.seek(state, &children) {
                self.tree.mark(self.entries[method].node, "done");
                self.tree.mark(node, "done");
                return Some(plan);
            }
            self.reject(method);
            self.show(state);
            self.t.note(format!(
                "{} {} leads to a dead end: back up and try the next method",
                domain.name(&task),
                method_name
            ));
        }
        self.tree.mark(node, "rejected");
        if entry != self.root {
            self.t.note(format!(
                "No method of {} works from here: it fails, and so does the choice above it",
                domain.name(&task)
            ));
        }
        None
    }

    /// Make the state table show `state`, changing only the cells that differ.
    fn show(&mut self, state: &State) {
        if self.shown.is_none_or(|shown| shown.at != state.at) {
            self.state_table.set_text(0, AT, &self.domain.places[state.at]);
        }
        if self.shown.is_none_or(|shown| shown.cash != state.cash) {
            self.state_table.set(0, CASH, state.cash);
        }
        if self.shown.is_none_or(|shown| shown.ticket != state.ticket) {
            self.state_table.set_text(0, TICKET, if state.ticket { "yes" } else { "no" });
        }
        self.shown = Some(*state);
    }

    fn count(&mut self) {
        self.decompositions += 1;
        self.t.set("tasks expanded", self.decompositions);
    }

    /// Mark an entry and everything below it as abandoned.
    fn reject(&self, entry: usize) {
        self.tree.mark(self.entries[entry].node, "rejected");
        for &child in &self.entries[entry].children {
            self.reject(child);
        }
    }

    /// Remove what an earlier, abandoned attempt built below a task that is tried again.
    fn discard(&mut self, entry: usize) {
        let children = std::mem::take(&mut self.entries[entry].children);
        for child in children {
            self.discard(child);
            self.tree.free(self.entries[child].node);
        }
    }

    fn add(&mut self, parent: usize, field: &str, value: usize, label: &str) -> usize {
        let node = self.tree.create_labelled(value, label);
        let child = self.make_entry(node);
        self.tree.set_child(self.entries[parent].node, field, node);
        self.entries[parent].children.push(child);
        child
    }
}

/// Breadth-first search over the primitive actions alone. Return the number of states expanded and the
/// length of the shortest plan (None if there is none).
fn flat_search(domain: &Domain, start: &State, goal: usize) -> (i64, Option<i64>) {
    let n = domain.places.len();
    let mut actions = Vec::new();
    for a in 0..n {
        for b in 0..n {
            if a != b {
                actions.push(Task { kind: "walk", a, b });
                actions.push(Task { kind: "taxi", a, b });
            }
        }
    }
    for &s in &domain.stations {
        actions.push(Task { kind: "buy", a: s, b: 0 });
        for &s2 in &domain.stations {
            if s != s2 {
                actions.push(Task { kind: "train", a: s, b: s2 });
            }
        }
    }
    let mut depth: HashMap<(usize, i64, bool), i64> = HashMap::from([((start.at, start.cash, start.ticket), 0)]);
    let mut frontier = VecDeque::from([*start]);
    let mut expanded = 0;
    while let Some(state) = frontier.pop_front() {
        expanded += 1;
        let here = depth[&(state.at, state.cash, state.ticket)];
        if state.at == goal {
            return (expanded, Some(here));
        }
        for action in &actions {
            let Some(after) = domain.apply(action, &state) else {
                continue;
            };
            let key = (after.at, after.cash, after.ticket);
            if let hash_map::Entry::Vacant(vacant) = depth.entry(key) {
                vacant.insert(here + 1);
                frontier.push_back(after);
            }
        }
    }
    (expanded, None)
}

/// Plan travel(start, goal) with the methods, then compare with a flat search.
fn htn_plan(domain: &Domain, start: usize, goal: usize, cash: i64, t: &Tracer) -> Option<Vec<Task>> {
    let mut planner = Planner::new(domain, t);
    let task = Task { kind: "travel", a: start, b: goal };
    let node = planner.tree.create_labelled(0, &domain.name(&task));
    let root = planner.make_entry(node);
    planner.root = root;
    let state = State { at: start, cash, ticket: false };
    let plan = planner.seek(&state, &[(task, root)]);
    match &plan {
        None => t.note(format!(
            "Every method has been tried: there is no way to do {} with {} in cash",
            domain.name(&task),
            cash
        )),
        Some(plan) => {
            t.note(format!("A plan of {} actions, found by expanding {} tasks", plan.len(), planner.decompositions))
        }
    }
    let (expanded, length) = flat_search(domain, &state, goal);
    t.set("flat search expanded", expanded);
    match length {
        None => t.note(format!(
            "A breadth-first search over the primitive actions expands all {expanded} reachable states and also \
             finds no plan"
        )),
        Some(length) => t.note(format!(
            "A breadth-first search over the primitive actions, with no methods, expands {expanded} states to find a \
             plan of {length} actions"
        )),
    }
    plan
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Expanding");
    t.legend("frontier", "Method chosen");
    t.legend("done", "Done");
    t.legend("rejected", "Failed");
    let places = input["places"].as_string_vec();
    let stations = input["stations"].as_string_vec();
    let distance: Vec<Vec<i64>> = input["distance"].as_array().iter().map(|row| row.as_i64_vec()).collect();
    let domain = Domain::new(
        places,
        &stations,
        distance,
        input["walk_limit"].as_i64(),
        input["taxi_base"].as_i64(),
        input["ticket_price"].as_i64(),
    );
    htn_plan(
        &domain,
        domain.index_of(input["start"].as_str()),
        domain.index_of(input["goal"].as_str()),
        input["cash"].as_i64(),
        t,
    );
}
