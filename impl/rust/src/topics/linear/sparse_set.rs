//! A sparse set: a set of small integers kept in two arrays that need no initialising, with
//! constant-time insert, remove, membership test and clear.

use algoviz::prelude::*;

/// Fresh memory holds whatever was there before: stand-in garbage from the generator.
fn garbage(prng: &mut Prng, universe: i64) -> Vec<i64> {
    (0..universe).map(|_| prng.next_int(universe)).collect()
}

/// A set of integers from 0 to universe - 1.
///
/// dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
/// dense. Neither array is ever cleared: x is a member exactly when the two agree,
/// sparse[x] < n and dense[sparse[x]] == x, whatever else the arrays hold.
struct SparseSet {
    t: Tracer,
    dense: TracedArray,
    sparse: TracedArray,
    n: i64,
}

impl SparseSet {
    fn new(t: &Tracer, universe: i64, prng: &mut Prng) -> SparseSet {
        let dense = t.array("dense", garbage(prng, universe));
        let sparse = t.array("sparse", garbage(prng, universe));
        let set = SparseSet { t: t.clone(), dense, sparse, n: 0 };
        set.dense.extent(set.n, universe);
        t.set("n", set.n);
        set
    }

    fn contains(&self, x: i64) -> bool {
        let found = self.find(x);
        self.done();
        found.is_some()
    }

    /// Add x at the end of dense. Returns false if it was already a member.
    fn insert(&mut self, x: i64) -> bool {
        if self.find(x).is_some() {
            self.done();
            return false;
        }
        self.dense.set(self.n, x);
        self.sparse.set(x, self.n);
        self.n += 1;
        self.dense.extent(self.n, self.dense.size());
        self.t.set("n", self.n);
        self.done();
        true
    }

    /// Move the last member into x's place in dense. Returns false if x was not a member.
    fn remove(&mut self, x: i64) -> bool {
        let Some(i) = self.find(x) else {
            self.done();
            return false;
        };
        let last = self.dense.get(self.n - 1);
        self.dense.set(i, last);
        self.sparse.set(last, i);
        self.n -= 1;
        self.dense.extent(self.n, self.dense.size());
        self.t.set("n", self.n);
        self.done();
        true
    }

    /// Empty the set in one step: nothing is erased, n just goes back to 0.
    fn clear(&mut self) {
        self.n = 0;
        self.dense.extent(self.n, self.dense.size());
        self.t.set("n", self.n);
        self.t.set("check", Json::Null);
    }

    /// The members in the order dense holds them: a walk over n entries, not the universe.
    fn members(&self) -> Vec<i64> {
        let mut found = Vec::new();
        let mut shown = String::new();
        for i in 0..self.n {
            let member = self.dense.get(i);
            found.push(member);
            if i > 0 {
                shown.push(' ');
            }
            shown += &member.to_string();
            self.t.set("members", shown.as_str());
        }
        found
    }

    /// Where x is in dense, if it is a member. The cross-check that makes garbage harmless.
    fn find(&self, x: i64) -> Option<i64> {
        self.sparse.pointer("x", x);
        let i = self.sparse.get(x);
        let n = self.n;
        let at = format!("sparse[{x}] = {i}");
        if i >= n {
            self.t.set("check", format!("{at}, not below n = {n}: not a member"));
            return None;
        }
        self.dense.pointer("i", i);
        let member = self.dense.get(i);
        let within = format!("dense[{i}] = ");
        if member != x {
            self.t.set("check", format!("{at} < {n}, but {within}{member}, not {x}: not a member"));
            return None;
        }
        self.t.set("check", format!("{at} < {n} and {within}{x}: a member"));
        Some(i)
    }

    fn done(&self) {
        self.sparse.pointer("x", -1);
        self.dense.pointer("i", -1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut items = SparseSet::new(t, input["universe"].as_i64(), &mut prng);
    for operation in input["operations"].as_array() {
        match operation[0].as_str() {
            "insert" => {
                items.insert(operation[1].as_i64());
            }
            "remove" => {
                items.remove(operation[1].as_i64());
            }
            "contains" => {
                items.contains(operation[1].as_i64());
            }
            "clear" => items.clear(),
            "members" => {
                items.members();
            }
            _ => {}
        }
    }
}
