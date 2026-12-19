//! A readers-writers lock: any number of readers may hold it together, but a writer holds it
//! alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
//! overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
//! while a writer is waiting, so a stream of writers can starve the readers instead. The threads
//! follow a script: each arrives at a given tick and holds the lock for a given number of ticks.

use std::collections::VecDeque;

use algoviz::prelude::*;

// rows of the lock table
const READING: usize = 0;
const WRITING: usize = 1;
const READERS_WAITING: usize = 2;
const WRITERS_WAITING: usize = 3;

#[derive(Clone, Copy, PartialEq)]
enum State {
    Arriving,
    Waiting,
    Holding,
    Finished,
}

fn tick_labels(ticks: i64) -> Vec<String> {
    (0..ticks).map(|tick| tick.to_string()).collect()
}

struct Lock {
    policy: String,
    t: Tracer,
    lock: TracedGrid,
    timeline: TracedGrid,
    ticks: i64,
    names: Vec<String>,
    writes: Vec<bool>,
    arrive: Vec<i64>,
    hold: Vec<i64>,
    state: Vec<State>,
    until: Vec<i64>,
    readers: VecDeque<usize>, // waiting readers, first come first
    writers: VecDeque<usize>, // waiting writers, first come first
    counts: [i64; 4],         // what the lock table shows
}

impl Lock {
    fn new(policy: &str, threads: &Json, ticks: i64, t: &Tracer) -> Lock {
        let mut lock = t.table("lock", &["reading", "writing", "readers waiting", "writers waiting"], &["count"]);
        let mut names = Vec::new();
        let mut writes = Vec::new();
        let mut arrive = Vec::new();
        let mut hold = Vec::new();
        for thread in threads.as_array() {
            names.push(thread[0].as_str().to_string());
            writes.push(thread[1].as_str() == "write");
            arrive.push(thread[2].as_i64());
            hold.push(thread[3].as_i64());
        }
        let timeline = t.table("timeline", &names, &tick_labels(ticks));
        let n = names.len();
        for row in 0..4 {
            lock.set(row, 0, 0);
        }
        Lock {
            policy: policy.to_string(),
            t: t.clone(),
            lock,
            timeline,
            ticks,
            names,
            writes,
            arrive,
            hold,
            state: vec![State::Arriving; n],
            until: vec![0; n], // the tick at which a holder lets go
            readers: VecDeque::new(),
            writers: VecDeque::new(),
            counts: [0; 4],
        }
    }

    /// Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did.
    fn simulate(&mut self) -> Vec<i64> {
        let n = self.names.len();
        let mut got = vec![-1i64; n];
        for now in 0..self.ticks {
            if self.state.iter().all(|&state| state == State::Finished) {
                break;
            }
            self.t.set("tick", now);
            for i in 0..n {
                // holders whose time is up let go
                if self.state[i] == State::Holding && self.until[i] == now {
                    self.state[i] = State::Finished;
                    if self.writes[i] {
                        self.count(WRITING, 0);
                    } else {
                        self.count(READING, self.counts[READING] - 1);
                    }
                }
            }
            for i in 0..n {
                // new arrivals queue up
                if self.state[i] == State::Arriving && self.arrive[i] == now {
                    self.state[i] = State::Waiting;
                    if self.writes[i] {
                        self.writers.push_back(i);
                    } else {
                        self.readers.push_back(i);
                    }
                }
            }
            self.count(READERS_WAITING, self.readers.len() as i64);
            self.count(WRITERS_WAITING, self.writers.len() as i64);
            self.admit(now);
            self.count(READERS_WAITING, self.readers.len() as i64);
            self.count(WRITERS_WAITING, self.writers.len() as i64);
            for i in 0..n {
                // this tick's column of the timeline
                if self.state[i] == State::Holding {
                    if got[i] < 0 {
                        got[i] = now;
                    }
                    self.timeline.mark(i, now, if self.writes[i] { "target" } else { "done" });
                } else if self.state[i] == State::Waiting {
                    self.timeline.mark(i, now, "frontier");
                }
            }
        }
        for i in 0..n {
            if got[i] < 0 && self.state[i] == State::Waiting {
                self.t.note(format!(
                    "{} has waited since tick {} and never got the lock: it is starved",
                    self.names[i], self.arrive[i]
                ));
            }
        }
        got
    }

    /// Show a new value in the lock table if it changed.
    fn count(&mut self, row: usize, value: i64) {
        if self.counts[row] != value {
            self.counts[row] = value;
            self.lock.set(row, 0, value);
        }
    }

    fn grant(&mut self, i: usize, now: i64) {
        self.state[i] = State::Holding;
        self.until[i] = now + self.hold[i];
        if self.writes[i] {
            self.count(WRITING, 1);
        } else {
            self.count(READING, self.counts[READING] + 1);
        }
    }

    /// Let in whoever the policy allows.
    fn admit(&mut self, now: i64) {
        if self.policy == "writers" && !self.writers.is_empty() {
            // A waiting writer goes next, and no new reader may pass it.
            if self.lock.get(WRITING, 0) == 0 && self.lock.get(READING, 0) == 0 {
                let first = self.writers.pop_front().unwrap();
                self.grant(first, now);
            }
            return;
        }
        if !self.readers.is_empty() && self.lock.get(WRITING, 0) == 0 {
            while let Some(first) = self.readers.pop_front() {
                self.grant(first, now); // readers share: all of them go in together
            }
        }
        if !self.writers.is_empty() && self.lock.get(WRITING, 0) == 0 && self.lock.get(READING, 0) == 0 {
            let first = self.writers.pop_front().unwrap();
            self.grant(first, now);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Reading");
    t.legend("target", "Writing");
    t.legend("frontier", "Waiting");
    let mut lock = Lock::new(input["policy"].as_str(), &input["threads"], input["ticks"].as_i64(), t);
    lock.simulate();
}
