//! Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
//! philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
//! for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
//! Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
//! most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum At {
    Thinking,
    Hungry,
    HasFirst,
    Eating,
    Done,
}

const MAX_STEPS: i64 = 300; // the scheduler stops here even if some philosopher has not finished

/// Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher
/// i's left and fork i + 1 (mod n) on the right.
struct Table<'a> {
    g: &'a TracedGraph,
    n: usize,
    strategy: String,
    meals: i64,
    prng: Prng,
    t: &'a Tracer,
    at: Vec<At>,
    eaten: Vec<i64>,
    holder: Vec<Option<usize>>, // who holds each fork, None if it is on the table
    seated: i64,                // for the waiter: how many philosophers are at the table
}

impl<'a> Table<'a> {
    fn new(g: &'a TracedGraph, strategy: &str, meals: i64, seed: u64, t: &'a Tracer) -> Table<'a> {
        let n = g.size() / 2;
        for i in 0..n {
            g.set_value(i, 0);
        }
        Table {
            g,
            n,
            strategy: strategy.to_string(),
            meals,
            prng: Prng::new(seed),
            t,
            at: vec![At::Thinking; n],
            eaten: vec![0; n],
            holder: vec![None; n],
            seated: 0,
        }
    }

    /// Run until everyone has eaten their meals. Return false if they deadlock.
    fn dine(&mut self) -> bool {
        for _ in 0..MAX_STEPS {
            let hungry: Vec<usize> = (0..self.n).filter(|&i| self.at[i] != At::Done).collect();
            if hungry.is_empty() {
                self.t.note(format!("Every philosopher has eaten {} times", self.meals));
                return true;
            }
            let ready: Vec<usize> = hungry.iter().copied().filter(|&i| self.can_move(i)).collect();
            if ready.is_empty() {
                self.deadlock(&hungry);
                return false;
            }
            let i = ready[self.prng.next_int(ready.len())];
            self.take_step(i);
        }
        true
    }

    /// The fork philosopher i picks up first, and the one second.
    fn forks(&self, i: usize) -> (usize, usize) {
        let left = i;
        let right = (i + 1) % self.n;
        if self.strategy == "ordered" && right < left {
            return (right, left); // always the lower-numbered fork first
        }
        (left, right)
    }

    /// The fork philosopher i is waiting for, or None.
    fn wanted(&self, i: usize) -> Option<usize> {
        let (first, second) = self.forks(i);
        match self.at[i] {
            At::Hungry => Some(first),
            At::HasFirst => Some(second),
            _ => None,
        }
    }

    fn can_move(&self, i: usize) -> bool {
        if self.at[i] == At::Done {
            return false;
        }
        if self.at[i] == At::Thinking {
            return self.strategy != "waiter" || self.seated < self.n as i64 - 1;
        }
        self.wanted(i).is_none_or(|fork| self.holder[fork].is_none())
    }

    /// Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other,
    /// finish eating and put both down.
    fn take_step(&mut self, i: usize) {
        let g = self.g;
        let n = self.n;
        let (first, second) = self.forks(i);
        let at = self.at[i];
        if at == At::Thinking {
            if self.strategy == "waiter" {
                self.seated += 1;
                self.t.set("seated", self.seated);
            }
            self.at[i] = At::Hungry;
            g.mark_node(i, "frontier");
            g.mark_edge(i, n + first, "active");
        } else if at == At::Hungry {
            self.holder[first] = Some(i);
            g.mark_edge(i, n + first, "path");
            self.at[i] = At::HasFirst;
            g.mark_edge(i, n + second, "active");
        } else if at == At::HasFirst {
            self.holder[second] = Some(i);
            g.mark_edge(i, n + second, "path");
            self.at[i] = At::Eating;
            g.mark_node(i, "done");
        } else {
            // eating: finish, and put both forks down
            self.holder[first] = None;
            self.holder[second] = None;
            g.mark_edge(i, n + first, "idle");
            g.mark_edge(i, n + second, "idle");
            self.eaten[i] += 1;
            g.set_value(i, self.eaten[i]);
            if self.strategy == "waiter" {
                self.seated -= 1;
                self.t.set("seated", self.seated);
            }
            self.at[i] = if self.eaten[i] == self.meals { At::Done } else { At::Thinking };
            g.mark_node(i, if self.at[i] == At::Done { "visited" } else { "idle" });
        }
    }

    /// Nobody can move: mark the forks everyone is waiting for.
    fn deadlock(&self, hungry: &[usize]) {
        for &i in hungry {
            if let Some(fork) = self.wanted(i) {
                self.g.mark_edge(i, self.n + fork, "pivot");
            }
        }
        self.t.note("Deadlock: every philosopher holds one fork and waits for a fork another one holds");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Hungry");
    t.legend("done", "Eating");
    t.legend("visited", "Finished");
    t.legend("active", "Reaching for");
    t.legend("path", "Holding");
    t.legend("pivot", "Waiting for ever");
    let g = t.graph("table", &input["table"]);
    let mut table = Table::new(&g, input["strategy"].as_str(), input["meals"].as_i64(), input["seed"].as_u64(), t);
    table.dine();
}
