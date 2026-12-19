//! Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
//! is, if there is still an order in which every process can be given the rest of its maximum claim,
//! finish, and hand back everything it holds. The safety check searches for that order.

use algoviz::prelude::*;

const AVAILABLE: usize = 0; // rows of the "available" table
const WORK: usize = 1;

fn labels(names: &Json) -> Vec<String> {
    names.as_array().iter().map(|name| name.as_str().to_string()).collect()
}

struct Banker<'a> {
    t: &'a Tracer,
    allocation: &'a mut TracedGrid,
    processes: Vec<String>,
    n: usize,
    m: usize,
    need: TracedGrid,
    available: TracedGrid,
    sequence: TracedQueue,
    marked: Vec<Vec<bool>>, // need cells that carry a mark
}

impl<'a> Banker<'a> {
    fn new(
        t: &'a Tracer,
        allocation: &'a mut TracedGrid,
        maximum: &TracedGrid,
        available: &[i64],
        processes: Vec<String>,
        resources: &[String],
    ) -> Banker<'a> {
        let n = allocation.rows();
        let m = allocation.cols();
        let need = t.table("need", &processes, resources);
        let available_table = t.table("available", &["available", "work"], resources);
        let sequence = t.queue("safe sequence");
        let mut banker = Banker {
            t,
            allocation,
            processes,
            n,
            m,
            need,
            available: available_table,
            sequence,
            marked: vec![vec![false; m]; n],
        };
        for i in 0..n {
            for r in 0..m {
                let most = maximum.get(i, r);
                let held = banker.allocation.get(i, r);
                banker.need.set(i, r, most - held); // what process i may still ask for
            }
        }
        for r in 0..m {
            banker.available.set(AVAILABLE, r, available[r]);
        }
        banker
    }

    fn resources(&self) -> usize {
        self.m
    }

    /// Look for an order in which every process can finish. Work starts as what is available;
    /// a process whose need fits in it can finish, and then its allocation joins the work.
    fn is_safe(&mut self) -> bool {
        self.clear_marks();
        while !self.sequence.is_empty() {
            self.sequence.pop();
        }
        for r in 0..self.m {
            let value = self.available.value(AVAILABLE, r);
            self.available.set(WORK, r, value);
        }
        let mut finished = vec![false; self.n];
        let mut count = 0;
        let mut progress = true;
        while progress {
            progress = false;
            for i in 0..self.n {
                if finished[i] || !self.fits(i) {
                    continue;
                }
                for r in 0..self.m {
                    let work = self.available.value(WORK, r);
                    let held = self.allocation.get(i, r);
                    self.available.set(WORK, r, work + held); // P_i finishes and releases everything
                    self.mark(i, r, "done");
                }
                finished[i] = true;
                self.sequence.push(i as i64);
                count += 1;
                progress = true;
            }
        }
        count == self.n
    }

    /// Process i asks for `amounts`. Grant it only if it stays within i's claim, is available
    /// now, and leaves the system in a safe state.
    fn request(&mut self, i: usize, amounts: &[i64]) -> bool {
        let name = self.processes[i].clone();
        for r in 0..self.m {
            if amounts[r] > self.need.value(i, r) {
                self.t.note(format!("{name} asks for more than its maximum claim: an error, refused"));
                return false;
            }
        }
        for r in 0..self.m {
            if amounts[r] > self.available.value(AVAILABLE, r) {
                self.t.note(format!("Not enough is available now: {name} must wait"));
                return false;
            }
        }
        self.move_by(i, amounts, 1); // pretend to grant it
        if self.is_safe() {
            self.t.note(format!("Still safe: {name}'s request is granted"));
            return true;
        }
        self.t.note(format!("No safe order would remain: {name} must wait, and the request is rolled back"));
        self.move_by(i, amounts, -1);
        false
    }

    /// Does process i's remaining need fit in the work vector?
    fn fits(&mut self, i: usize) -> bool {
        for r in 0..self.m {
            let need = self.need.get(i, r);
            let work = self.available.value(WORK, r);
            if need > work {
                self.mark(i, r, "frontier"); // short of this resource, for now
                return false;
            }
        }
        true
    }

    /// Hand `amounts` to process i (sign 1) or take them back (sign -1).
    fn move_by(&mut self, i: usize, amounts: &[i64], sign: i64) {
        for r in 0..self.m {
            let delta = sign * amounts[r];
            if delta == 0 {
                continue;
            }
            let available = self.available.value(AVAILABLE, r);
            self.available.set(AVAILABLE, r, available - delta);
            let held = self.allocation.value(i, r);
            self.allocation.set(i, r, held + delta);
            let need = self.need.value(i, r);
            self.need.set(i, r, need - delta);
        }
    }

    fn mark(&mut self, i: usize, r: usize, state: &str) {
        self.need.mark(i, r, state);
        self.marked[i][r] = true;
    }

    fn clear_marks(&mut self) {
        for i in 0..self.n {
            for r in 0..self.m {
                if self.marked[i][r] {
                    self.need.mark(i, r, "idle");
                    self.marked[i][r] = false;
                }
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Can finish");
    t.legend("frontier", "Short");
    t.legend("target", "Granted");
    t.legend("rejected", "Refused");
    let mut allocation = t.grid("allocation", &input["allocation"]);
    let maximum = t.grid("max", &input["max"]);
    let processes = labels(&input["allocation"]["row_labels"]);
    let resources = labels(&input["allocation"]["col_labels"]);
    let mut banker =
        Banker::new(t, &mut allocation, &maximum, &input["available"].as_i64_vec(), processes.clone(), &resources);
    let requests = input["requests"].as_array();
    let rows: Vec<String> = requests.iter().map(|request| processes[request[0].as_usize()].clone()).collect();
    let mut table = t.table("requests", &rows, &resources);
    for (k, request) in requests.iter().enumerate() {
        let amounts = request[1].as_i64_vec();
        for r in 0..banker.resources() {
            table.set(k, r, amounts[r]);
        }
    }

    if banker.is_safe() {
        t.note("The starting state is safe");
    } else {
        t.note("The starting state is not safe: no order lets every process finish");
    }
    for (k, request) in requests.iter().enumerate() {
        let process = request[0].as_usize();
        let amounts = request[1].as_i64_vec();
        for r in 0..banker.resources() {
            table.mark(k, r, "active");
        }
        let granted = banker.request(process, &amounts);
        for r in 0..banker.resources() {
            table.mark(k, r, if granted { "target" } else { "rejected" });
        }
    }
}
