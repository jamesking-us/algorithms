//! Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
//! and belongs to the server with the highest score. When a server leaves, only its own keys move,
//! each to its runner-up; when one joins, it takes only the keys on which it now scores highest.

use algoviz::prelude::*;

/// A 32-bit number computed from every letter of the text, then scrambled so that texts
/// differing in one letter get unrelated numbers.
fn hash_of(text: &str) -> u32 {
    let mut h: u32 = 0;
    for &letter in text.as_bytes() {
        h = h.wrapping_mul(37).wrapping_add(letter as u32); // unsigned arithmetic keeps 32 bits
    }
    h ^= h >> 16;
    h = h.wrapping_mul(0x85EB_CA6B);
    h ^= h >> 13;
    h = h.wrapping_mul(0xC2B2_AE35);
    h ^= h >> 16;
    h
}

/// The weight of a key on a server: a hash of the two names together, from 0 to 999.
fn score(key: &str, server: &str) -> i64 {
    (hash_of(&format!("{key}@{server}")) % 1000) as i64
}

struct Rendezvous {
    t: Tracer,
    servers: Vec<String>, // every server that may ever be up: its number is its place here
    keys: Vec<String>,
    scores: TracedGrid,
    holders: TracedBuckets,
    up: Vec<bool>,
    left: Vec<bool>, // has left at some time, so its column is struck out
    owner: Vec<Option<usize>>,
}

impl Rendezvous {
    fn new(t: &Tracer, servers: Vec<String>, keys: Vec<String>) -> Rendezvous {
        let scores = t.table("scores", &keys, &servers);
        let holders = t.labelled_buckets("servers", servers.len(), &servers);
        let (s, k) = (servers.len(), keys.len());
        Rendezvous {
            t: t.clone(),
            servers,
            keys,
            scores,
            holders,
            up: vec![false; s],
            left: vec![false; s],
            owner: vec![None; k],
        }
    }

    /// Score key k on every server that is up and give it to the highest. Ties go to the earlier server.
    fn place(&mut self, k: usize) -> Option<usize> {
        let mut best = None;
        let mut best_score = -1;
        for s in 0..self.server_count() {
            if self.up[s] {
                let value = score(&self.keys[k], &self.servers[s]);
                self.scores.set(k, s, value);
                if value > best_score {
                    best = Some(s);
                    best_score = value;
                }
            }
        }
        self.assign(k, best.unwrap());
        best
    }

    /// Take a server away. Each of its keys goes to the best of the servers still up, read from
    /// the scores already known; no other key moves. Return how many keys moved.
    fn leave(&mut self, s: usize) -> i64 {
        self.up[s] = false;
        self.left[s] = true;
        for k in 0..self.key_count() {
            self.scores.mark(k, s, "rejected");
        }
        let mut moved = 0;
        for k in 0..self.key_count() {
            if self.owner[k] != Some(s) {
                continue;
            }
            let mut best = None;
            let mut best_score = -1;
            for other in 0..self.server_count() {
                if self.up[other] {
                    let value = self.scores.get(k, other);
                    if value > best_score {
                        best = Some(other);
                        best_score = value;
                    }
                }
            }
            self.assign(k, best.unwrap());
            moved += 1;
        }
        moved
    }

    /// Bring a server up. It scores every key, and takes a key only where it beats the key's
    /// present owner. Return how many keys moved.
    fn join(&mut self, s: usize) -> i64 {
        self.up[s] = true;
        let mut moved = 0;
        for k in 0..self.key_count() {
            if self.left[s] {
                self.scores.mark(k, s, "idle");
            }
            let value = score(&self.keys[k], &self.servers[s]);
            self.scores.set(k, s, value);
            let owner = self.owner[k].unwrap();
            let current = self.scores.get(k, owner);
            if value > current || (value == current && s < owner) {
                self.assign(k, s);
                moved += 1;
            }
        }
        self.left[s] = false;
        moved
    }

    /// Find a key's server as a client would: the highest score among the servers that are up.
    fn lookup(&self, k: usize) -> usize {
        let mut best = 0;
        let mut best_score = -1;
        for s in 0..self.server_count() {
            if self.up[s] {
                let value = self.scores.get(k, s);
                if value > best_score {
                    best = s;
                    best_score = value;
                }
            }
        }
        self.t.note(format!(
            "{} scores {best_score} on {}, higher than on any other server that is up",
            self.keys[k], self.servers[best]
        ));
        best
    }

    fn count_up(&self) -> usize {
        self.up.iter().filter(|&&u| u).count()
    }

    /// How many keys would change server under `hash mod servers` when the number of servers changes.
    fn moved_by_modulo(&self, before: usize, after: usize) -> i64 {
        let mut moved = 0;
        for key in &self.keys {
            let h = hash_of(key);
            if h % before as u32 != h % after as u32 {
                moved += 1;
            }
        }
        moved
    }

    fn bring_up(&mut self, s: usize) {
        self.up[s] = true;
    }

    fn is_up(&self, s: usize) -> bool {
        self.up[s]
    }

    fn key_count(&self) -> usize {
        self.keys.len()
    }

    fn server_count(&self) -> usize {
        self.servers.len()
    }

    /// Move key k to server s: out of its old server's list, into the new one's.
    fn assign(&mut self, k: usize, s: usize) {
        if let Some(old) = self.owner[k] {
            if self.up[old] {
                self.scores.mark(k, old, "idle"); // a server that has gone keeps its column struck out
            }
            for i in 0..self.holders.size(old) {
                if self.holders.peek_key(old, i) == k as i64 {
                    self.holders.remove(old, i);
                    break;
                }
            }
        }
        self.owner[k] = Some(s);
        self.scores.mark(k, s, "done");
        self.holders.put_labelled(s, k, &self.keys[k]);
    }
}

fn index_of(names: &[String], name: &str) -> usize {
    names.iter().position(|n| n == name).unwrap_or(names.len())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Highest score: owner");
    t.legend("rejected", "Server gone");
    let servers = input["servers"].as_string_vec();
    let keys = input["keys"].as_string_vec();
    let mut hrw = Rendezvous::new(t, servers.clone(), keys.clone());
    for name in input["up"].as_array() {
        hrw.bring_up(index_of(&servers, name.as_str()));
    }
    for k in 0..hrw.key_count() {
        hrw.place(k);
    }
    let count = keys.len();
    for operation in input["operations"].as_array() {
        let op = operation[0].as_str();
        let what = operation[1].as_str();
        let before = hrw.count_up();
        if op == "leave" && hrw.is_up(index_of(&servers, what)) && before > 1 {
            let moved = hrw.leave(index_of(&servers, what));
            let modulo = hrw.moved_by_modulo(before, before - 1);
            t.note(format!(
                "{moved} of {count} keys moved off {what}. Under hash mod servers, going from {before} to {} would move {modulo}",
                before - 1
            ));
        } else if op == "join" && !hrw.is_up(index_of(&servers, what)) {
            let moved = hrw.join(index_of(&servers, what));
            let modulo = hrw.moved_by_modulo(before, before + 1);
            t.note(format!(
                "{moved} of {count} keys moved to {what}. Under hash mod servers, going from {before} to {} would move {modulo}",
                before + 1
            ));
        } else if op == "lookup" {
            hrw.lookup(index_of(&keys, what));
        }
    }
}
