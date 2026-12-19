//! Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
//! places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
//! b^2 slots and its own hash, drawn at random until no two of its keys collide.

use algoviz::prelude::*;

const PRIME: i64 = 101; // keys must be smaller than this
const COLUMNS: [&str; 5] = ["keys", "slots", "a", "b", "tries"];

/// A member of the universal family: ((a * key + b) mod 101) mod size.
fn universal(a: i64, b: i64, key: i64, size: i64) -> i64 {
    (a * key + b).rem_euclid(PRIME) % size
}

fn formula(a: i64, b: i64, x: &str, size: i64) -> String {
    format!("(({a}*{x} + {b}) mod {PRIME}) mod {size}")
}

/// A set of distinct keys below 101, fixed when it is built.
struct PerfectHashSet {
    t: Tracer,
    prng: Prng,
    first: TracedBuckets,
    hash: (i64, i64), // a and b of the first-level hash
    params: TracedGrid,
    starts: Vec<i64>, // where each bucket's table begins in the second level
    sizes: Vec<i64>,
    second: TracedBuckets,
}

impl PerfectHashSet {
    fn new(t: &Tracer, keys: &[i64], seed: u64) -> PerfectHashSet {
        let mut prng = Prng::new(seed);
        let mut first = t.buckets("first level", keys.len());
        let hash = first_level(t, &mut prng, &mut first, keys);
        let bucket_names: Vec<String> = (0..keys.len()).map(|j| j.to_string()).collect();
        let params = t.table("second-level hashes", &bucket_names, &COLUMNS);
        // Where each bucket's table begins in the second level, and its labels: "j.s" for slot s of bucket j.
        let mut starts = Vec::new();
        let mut sizes = Vec::new();
        let mut labels: Vec<String> = Vec::new();
        for j in 0..first.count() {
            let size = (first.size(j) * first.size(j)) as i64;
            starts.push(labels.len() as i64);
            sizes.push(size);
            for s in 0..size {
                labels.push(format!("{j}.{s}"));
            }
        }
        let second = t.labelled_buckets("second level", labels.len(), &labels);
        let mut set = PerfectHashSet { t: t.clone(), prng, first, hash, params, starts, sizes, second };
        for j in 0..set.first.count() {
            set.second_level(j);
        }
        set
    }

    /// Two reads: the key's row of parameters, then one slot of the second level.
    fn contains(&self, key: i64) -> bool {
        let n = self.first.count() as i64;
        let (a, b) = self.hash;
        let j = universal(a, b, key, n);
        self.t.set("h", format!("{} = {j}", formula(a, b, &key.to_string(), n)));
        let size = self.sizes[j as usize];
        if size == 0 {
            self.params.get(j, 1);
            self.t.note(format!("Bucket {j} has no keys, so {key} is not in the set"));
            return false;
        }
        let a = self.params.get(j, 2);
        let b = self.params.get(j, 3);
        let slot = universal(a, b, key, size);
        self.t.set("h", format!("{} = {slot}", formula(a, b, &key.to_string(), size)));
        let at = self.starts[j as usize] + slot;
        self.second.probe(at);
        if self.second.size(at) == 1 && self.second.key(at, 0) == key {
            return true;
        }
        self.t.note(format!("{key} is not in the set: slot {j}.{slot} is the only place it could be"));
        false
    }

    /// Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots.
    fn second_level(&mut self, j: usize) {
        let count = self.first.size(j);
        let size = self.sizes[j];
        let start = self.starts[j];
        self.params.set(j, 0, count);
        self.params.set(j, 1, size);
        if count == 0 {
            return;
        }
        let mut tries = 0;
        loop {
            tries += 1;
            let (a, b) = draw(&mut self.prng);
            self.params.set(j, 2, a);
            self.params.set(j, 3, b);
            self.params.set(j, 4, tries);
            self.t.set("h", formula(a, b, "x", size));
            let mut placed: Vec<i64> = Vec::new();
            for i in 0..count {
                let key = self.first.key(j, i);
                let slot = start + universal(a, b, key, size);
                self.second.probe(slot);
                if self.second.size(slot) == 1 {
                    self.t.note(format!(
                        "{key} collides with {} in slot {j}.{}: empty this table and draw again",
                        self.second.peek_key(slot, 0),
                        slot - start
                    ));
                    for &taken in &placed {
                        self.second.remove(taken, 0);
                    }
                    break;
                }
                self.second.put(slot, key);
                placed.push(slot);
            }
            if placed.len() == count {
                return;
            }
        }
    }
}

/// A random member of the universal family: 1 <= a < 101, 0 <= b < 101.
fn draw(prng: &mut Prng) -> (i64, i64) {
    let a = 1 + prng.next_int(PRIME - 1);
    let b = prng.next_int(PRIME);
    (a, b)
}

/// Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n.
fn first_level(t: &Tracer, prng: &mut Prng, first: &mut TracedBuckets, keys: &[i64]) -> (i64, i64) {
    let n = keys.len() as i64;
    loop {
        let (a, b) = draw(prng);
        t.set("h", formula(a, b, "x", n));
        for &key in keys {
            first.put(universal(a, b, key, n), key);
        }
        let space: i64 = (0..n).map(|j| (first.size(j) * first.size(j)) as i64).sum();
        t.set("second-level slots", format!("sum of squares = {space}, at most {}", 4 * n));
        if space <= 4 * n {
            return (a, b);
        }
        t.note(format!(
            "The buckets are too uneven: {space} slots would be more than {}. Draw another first hash",
            4 * n
        ));
        first.resize(n);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let keys = input["keys"].as_i64_vec();
    let set = PerfectHashSet::new(t, &keys, input["seed"].as_u64());
    for key in input["lookups"].as_array() {
        set.contains(key.as_i64());
    }
}
