//! Dependency resolution: choose one version of every package that is needed so that each range
//! written by a chosen version is met. Backtracking does it: take the next package something needs, try its
//! versions newest first, and go back when none fits. Conflict learning makes it bearable: at a dead end,
//! write down which earlier choices caused it. Those choices can never appear together in a solution, so
//! the search jumps straight back to one of them and never walks into the same dead end again.

use algoviz::prelude::*;

/// One need of a version: a package, and the lowest and highest version of it that is accepted.
#[derive(Clone)]
struct Need {
    package: usize,
    lowest: i64,
    highest: i64,
}

/// A choice: a package and the place of one of its versions.
struct Choice {
    package: usize,
    place: usize,
}

/// What can be installed: packages, their versions (newest first), and for each version the packages it
/// needs, each with the lowest and highest version it accepts.
struct Registry {
    names: Vec<String>,
    versions: Vec<Vec<i64>>,
    needs: Vec<Vec<Vec<Need>>>, // needs[p][i]: what version number i of package p needs
}

impl Registry {
    fn new(packages: &Json) -> Registry {
        let mut registry = Registry { names: Vec::new(), versions: Vec::new(), needs: Vec::new() };
        for package in packages.as_array() {
            registry.names.push(package["name"].as_str().to_string());
        }
        for package in packages.as_array() {
            let mut listed: Vec<i64> = Vec::new();
            let mut wanted: Vec<Vec<Need>> = Vec::new();
            for release in package["versions"].as_array() {
                let mut wants = Vec::new();
                for need in release["needs"].as_array() {
                    wants.push(Need {
                        package: registry.index(need[0].as_str()),
                        lowest: need[1].as_i64(),
                        highest: need[2].as_i64(),
                    });
                }
                let version = release["version"].as_i64();
                let mut place = 0; // keep the versions in falling order: an insertion sort
                while place < listed.len() && listed[place] > version {
                    place += 1;
                }
                listed.insert(place, version);
                wanted.insert(place, wants);
            }
            registry.versions.push(listed);
            registry.needs.push(wanted);
        }
        registry
    }

    fn size(&self) -> usize {
        self.names.len()
    }

    fn count(&self, package: usize) -> usize {
        self.versions[package].len()
    }

    fn newest(&self) -> i64 {
        let mut best = 0;
        for listed in &self.versions {
            best = best.max(listed[0]);
        }
        best
    }

    fn index(&self, name: &str) -> usize {
        self.names.iter().position(|n| n == name).unwrap_or(usize::MAX)
    }
}

struct Resolver<'a> {
    registry: &'a Registry,
    learn: bool,
    table: &'a mut TracedGrid,
    learned: Option<&'a mut TracedGrid>,
    t: &'a Tracer,
    chosen: Vec<Option<usize>>,  // for each package the place of its chosen version
    order: Vec<usize>,           // the packages in the order they were chosen
    conflicts: Vec<Vec<Choice>>, // learned: choices that cannot all be made together
    used: Vec<i64>,              // how often each learned conflict has ruled a version out
    attempts: i64,
}

impl<'a> Resolver<'a> {
    fn new(
        registry: &'a Registry,
        learn: bool,
        table: &'a mut TracedGrid,
        learned: Option<&'a mut TracedGrid>,
        t: &'a Tracer,
    ) -> Resolver<'a> {
        Resolver {
            registry,
            learn,
            table,
            learned,
            t,
            chosen: vec![None; registry.size()],
            order: Vec::new(),
            conflicts: Vec::new(),
            used: Vec::new(),
            attempts: 0,
        }
    }

    fn version(&self, package: usize) -> i64 {
        self.registry.versions[package][self.chosen[package].unwrap()]
    }

    /// Choose versions until nothing more is needed. Return None on success. On failure return the
    /// packages whose present choices are to blame: with those choices there is no solution.
    fn solve(&mut self) -> Option<Vec<bool>> {
        let (p, needed_by) = self.next_needed()?;
        let mut blame = vec![false; self.registry.size()];
        if let Some(q) = needed_by {
            blame[q] = true;
        }
        for i in 0..self.registry.count(p) {
            if let Some(q) = self.clash(p, i) {
                blame[q] = true;
                self.table.mark(p, self.column(p, i), "target");
                continue;
            }
            let known = if self.learn { self.ruled_out(p, i) } else { None };
            if let Some(known) = known {
                for choice in &self.conflicts[known] {
                    if choice.package != p {
                        blame[choice.package] = true;
                    }
                }
                self.table.mark(p, self.column(p, i), "visited");
                self.used[known] += 1;
                if let Some(learned) = self.learned.as_deref_mut() {
                    learned.set(known, 0, self.used[known]);
                }
                continue;
            }
            self.chosen[p] = Some(i);
            self.order.push(p);
            self.attempts += 1;
            self.t.set("versions tried", self.attempts);
            self.table.mark(p, self.column(p, i), "done");
            let below = self.solve()?;
            self.order.pop();
            self.chosen[p] = None;
            self.table.mark(p, self.column(p, i), "frontier");
            if self.learn && !below[p] {
                self.forget(p);
                return Some(below); // the dead end did not depend on p at all: no other version of p can help
            }
            for other in 0..self.registry.size() {
                if below[other] && other != p {
                    blame[other] = true;
                }
            }
        }
        self.forget(p);
        if self.learn {
            self.learn_conflict(&blame, p);
        }
        Some(blame)
    }

    /// The column of the table that shows version number i of a package.
    fn column(&self, package: usize, i: usize) -> i64 {
        self.registry.newest() - self.registry.versions[package][i]
    }

    /// The first package that a chosen version needs and that has no version chosen yet, and the package
    /// that needs it; None when every need is met. The first package of all is the root.
    fn next_needed(&self) -> Option<(usize, Option<usize>)> {
        if self.order.is_empty() {
            return Some((0, None));
        }
        for &q in &self.order {
            for need in &self.registry.needs[q][self.chosen[q].unwrap()] {
                if self.chosen[need.package].is_none() {
                    return Some((need.package, Some(q)));
                }
            }
        }
        None
    }

    /// A chosen package whose range version i of package p breaks, or that breaks a range of that version;
    /// None if it fits with every choice made so far.
    fn clash(&self, p: usize, i: usize) -> Option<usize> {
        let v = self.registry.versions[p][i];
        for &q in &self.order {
            for need in &self.registry.needs[q][self.chosen[q].unwrap()] {
                if need.package == p && (v < need.lowest || v > need.highest) {
                    return Some(q);
                }
            }
            for need in &self.registry.needs[p][i] {
                if need.package == q && (self.version(q) < need.lowest || self.version(q) > need.highest) {
                    return Some(q);
                }
            }
        }
        None
    }

    /// A learned conflict that choosing version i of package p would complete.
    fn ruled_out(&self, p: usize, i: usize) -> Option<usize> {
        for k in 0..self.conflicts.len() {
            let mut complete = true;
            for choice in &self.conflicts[k] {
                let made = if choice.package == p {
                    choice.place == i
                } else {
                    self.chosen[choice.package] == Some(choice.place)
                };
                if !made {
                    complete = false;
                }
            }
            if complete {
                return Some(k);
            }
        }
        None
    }

    /// Record that the choices blamed leave package p without a version.
    fn learn_conflict(&mut self, blame: &[bool], p: usize) {
        let mut conflict = Vec::new();
        let mut text = String::new();
        for &q in &self.order {
            if !blame[q] {
                continue;
            }
            conflict.push(Choice { package: q, place: self.chosen[q].unwrap() });
            if !text.is_empty() {
                text += " + ";
            }
            text += &format!("{} {}", self.registry.names[q], self.version(q));
        }
        self.conflicts.push(conflict);
        self.used.push(0);
        if let Some(learned) = self.learned.as_deref_mut() {
            let what = if text.is_empty() { "whatever is chosen" } else { text.as_str() };
            let row = learned.add_labelled_row(&format!("{what}: no {}", self.registry.names[p]));
            learned.set(row, 0, 0);
        }
    }

    /// Going back past package p: what was found out about its versions held only for the choices made
    /// before it.
    fn forget(&mut self, p: usize) {
        for i in 0..self.registry.count(p) {
            self.table.mark(p, self.column(p, i), "idle");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Chosen");
    t.legend("target", "Clashes with a choice already made");
    t.legend("frontier", "Tried: led to a dead end");
    t.legend("visited", "Skipped: a learned conflict rules it out");
    let registry = Registry::new(&input["packages"]);
    let learn = input["learn"].as_bool();
    let newest = registry.newest();
    let columns: Vec<String> = (0..newest).map(|c| format!("v{}", newest - c)).collect();
    let mut table = t.table("versions", &registry.names, &columns);
    for p in 0..registry.size() {
        for &v in &registry.versions[p] {
            table.set(p, newest - v, v);
        }
    }
    let mut learned = if learn { Some(t.table("learned conflicts", NO_LABELS, &["times used"])) } else { None };
    let mut resolver = Resolver::new(&registry, learn, &mut table, learned.as_mut(), t);
    t.set("versions tried", 0);
    let failed = resolver.solve();
    let tried = resolver.attempts;
    if failed.is_none() {
        let mut picked = String::new();
        for &p in &resolver.order {
            if !picked.is_empty() {
                picked += ", ";
            }
            picked += &format!("{} {}", registry.names[p], resolver.version(p));
        }
        t.note(format!("Solved after trying {tried} versions: {picked}"));
    } else if learn {
        t.note(format!(
            "There is no solution, found after trying {tried} versions. The learned conflicts, read from the top, are \
             the explanation: each follows from the ranges and the lines above it"
        ));
    } else {
        t.note(format!("There is no solution, found after trying {tried} versions"));
    }
}
