//! Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
//! raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
//! while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
//! The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
//! then a seeded random choice.

use algoviz::prelude::*;

const TURN: usize = 2; // rows 0 and 1 of the shared table are the flags

/// The steps of each thread's loop.
#[derive(Clone, Copy, PartialEq)]
enum Step {
    Raise,
    GiveTurn,
    CheckFlag,
    CheckTurn,
    Critical,
    Lower,
}

const LINES: [&str; 6] =
    ["flag[me] = 1", "turn = other", "while flag[other]", "and turn == other", "critical section", "flag[me] = 0"];
const MAX_STEPS: i64 = 200; // the scheduler stops here even if a thread has not finished

/// Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all.
fn program_of(variant: &str) -> Vec<Step> {
    use Step::*;
    if variant == "turn-first" {
        return vec![GiveTurn, Raise, CheckFlag, CheckTurn, Critical, Lower];
    }
    if variant == "flags-only" {
        return vec![Raise, CheckFlag, Critical, Lower];
    }
    vec![Raise, GiveTurn, CheckFlag, CheckTurn, Critical, Lower]
}

fn line_labels(program: &[Step]) -> Vec<String> {
    program.iter().map(|&step| LINES[step as usize].to_string()).collect()
}

struct Peterson {
    program: Vec<Step>,
    rounds: i64,
    t: Tracer,
    shared: TracedGrid,
    code: TracedGrid,
    chart: TracedPlot,
    pc: [usize; 2], // the position in the program of each thread's next step
    done: [i64; 2], // rounds finished
    inside: i64,
    most: i64,
}

impl Peterson {
    fn new(variant: &str, rounds: i64, t: &Tracer) -> Peterson {
        let program = program_of(variant);
        let mut shared = t.table("shared", &["flag[0]", "flag[1]", "turn"], &["value"]);
        let code = t.table("program", &["T0", "T1"], &line_labels(&program));
        let chart = t.plot("critical section", &["threads inside"], "step", "threads");
        for row in 0..3 {
            shared.set(row, 0, 0);
        }
        for i in 0..2 {
            code.mark(i, 0, "active");
        }
        chart.add("threads inside", 0, 0);
        Peterson { program, rounds, t: t.clone(), shared, code, chart, pc: [0, 0], done: [0, 0], inside: 0, most: 0 }
    }

    /// Run the threads until both have finished their rounds. Return the most that were ever
    /// inside the critical section at once.
    fn simulate(&mut self, schedule: &str, seed: u64) -> i64 {
        let mut prng = Prng::new(seed);
        let mut running: Option<usize> = None;
        let schedule = schedule.as_bytes();
        for now in 1..=MAX_STEPS {
            if self.done[0] == self.rounds && self.done[1] == self.rounds {
                break;
            }
            if self.stuck() {
                self.t.note("Both flags are up and each thread waits for the other's to fall: they wait for ever");
                break;
            }
            let mut i: usize = if now as usize <= schedule.len() {
                (schedule[now as usize - 1] - b'0') as usize
            } else {
                prng.next_int(2usize)
            };
            if self.done[i] == self.rounds {
                i = 1 - i; // a finished thread has nothing left to run
            }
            if running != Some(i) {
                running = Some(i);
                self.t.set("running", format!("T{i}"));
            }
            self.step(i, now);
        }
        self.t.set("most inside at once", self.most);
        self.most
    }

    fn at(&self, i: usize) -> Step {
        self.program[self.pc[i]]
    }

    fn has(&self, step: Step) -> bool {
        self.program.contains(&step)
    }

    /// Move thread i's program counter to `step`, and show where it is.
    fn go(&mut self, i: usize, step: Step) {
        self.code.mark(i, self.pc[i], "idle");
        self.pc[i] = self.program.iter().position(|&s| s == step).unwrap_or(self.program.len());
        self.code.mark(i, self.pc[i], if step == Step::Critical { "path" } else { "active" });
    }

    fn next(&self, i: usize) -> Step {
        self.program[self.pc[i] + 1]
    }

    /// Is every unfinished thread spinning on a flag that can no longer change?
    fn stuck(&self) -> bool {
        for i in 0..2 {
            if self.done[i] < self.rounds
                && (self.at(i) != Step::CheckFlag || self.has(Step::CheckTurn) || self.shared.value(1 - i, 0) == 0)
            {
                return false;
            }
        }
        true
    }

    /// Thread i carries out its next step, which reads or writes one shared variable.
    fn step(&mut self, i: usize, now: i64) {
        let other = 1 - i;
        match self.at(i) {
            Step::Raise => {
                self.shared.set(i, 0, 1);
                let next = self.next(i);
                self.go(i, next);
            }
            Step::GiveTurn => {
                self.shared.set(TURN, 0, other);
                let next = self.next(i);
                self.go(i, next);
            }
            Step::CheckFlag => {
                if self.shared.get(other, 0) == 0 {
                    self.enter(i, now); // the other thread does not want in
                } else if self.has(Step::CheckTurn) {
                    self.go(i, Step::CheckTurn);
                }
                // otherwise spin on the flag
            }
            Step::CheckTurn => {
                if self.shared.get(TURN, 0) == other as i64 {
                    self.go(i, Step::CheckFlag); // the other thread has the turn: keep waiting
                } else {
                    self.enter(i, now);
                }
            }
            Step::Critical => {
                // leave the critical section
                self.chart.add("threads inside", now, self.inside);
                self.inside -= 1;
                self.chart.add("threads inside", now, self.inside);
                self.go(i, Step::Lower);
            }
            Step::Lower => {
                self.shared.set(i, 0, 0);
                self.done[i] += 1;
                if self.done[i] == self.rounds {
                    self.code.mark(i, self.pc[i], "done");
                } else {
                    let first = self.program[0];
                    self.go(i, first);
                }
            }
        }
    }

    fn enter(&mut self, i: usize, now: i64) {
        self.go(i, Step::Critical);
        self.chart.add("threads inside", now, self.inside);
        self.inside += 1;
        self.chart.add("threads inside", now, self.inside);
        self.most = self.most.max(self.inside);
        if self.inside > 1 {
            self.t.note("Both threads are in the critical section: mutual exclusion is broken");
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Next step");
    t.legend("path", "In critical section");
    t.legend("done", "Finished");
    let mut peterson = Peterson::new(input["variant"].as_str(), input["rounds"].as_i64(), t);
    peterson.simulate(input["schedule"].as_str(), input["seed"].as_u64());
}
