//! Branch predictors: guess whether each conditional branch will be taken before it is known, and count
//! the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
//! the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
//! its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).

use algoviz::prelude::*;

const SLOTS: i64 = 4; // entries in a table: a branch at address pc uses entry pc mod 4, and two history bits make 4 patterns
// rows of the predictors table
const ALWAYS: usize = 0;
const ONE_BIT: usize = 1;
const TWO_BIT: usize = 2;
const HISTORY: usize = 3;
const NAMES: [&str; 4] = ["always taken", "one-bit", "two-bit", "history"];
const MISSES: i64 = SLOTS; // the column of wrong guesses

/// The branches a small program executes, as (address, taken) pairs. Each round every branch runs once, in order.
/// A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever; a branch with a percentage
/// is taken at random that often.
fn branch_trace(branches: &Json, rounds: usize, prng: &mut Prng) -> Vec<(i64, bool)> {
    let mut trace = Vec::new();
    for r in 0..rounds {
        for branch in branches.as_array() {
            let taken = if branch.contains("pattern") {
                let pattern = branch["pattern"].as_str().as_bytes();
                pattern[r % pattern.len()] == b'T'
            } else {
                let roll = prng.next_int(100i64);
                roll < branch["percent"].as_i64()
            };
            trace.push((branch["pc"].as_i64(), taken));
        }
    }
    trace
}

/// A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3.
fn counted(counter: i64, taken: bool) -> i64 {
    if taken {
        return if counter < 3 { counter + 1 } else { 3 };
    }
    if counter > 0 { counter - 1 } else { 0 }
}

struct Predictors<'a> {
    table: &'a mut TracedGrid,
    history: i64, // the last two outcomes as a number: older outcome in the high bit, taken = 1
    misses: [i64; 4],
}

impl<'a> Predictors<'a> {
    fn new(table: &'a mut TracedGrid) -> Predictors<'a> {
        for slot in 0..SLOTS {
            table.set(ONE_BIT, slot, 0); // "not taken last time"
            table.set(TWO_BIT, slot, 1); // weakly not taken
            table.set(HISTORY, slot, 1);
        }
        for row in 0..4 {
            table.set(row, MISSES, 0);
        }
        Predictors { table, history: 0, misses: [0; 4] }
    }

    /// Every predictor guesses the branch at `pc`, then learns the outcome. Returns the four guesses.
    fn branch(&mut self, pc: i64, taken: bool) -> [bool; 4] {
        let table = &mut *self.table;
        let slot = pc % SLOTS;
        let last = table.get(ONE_BIT, slot);
        let counter = table.get(TWO_BIT, slot);
        let by_history = table.get(HISTORY, self.history);
        let guesses = [true, last == 1, counter >= 2, by_history >= 2];
        for row in ALWAYS..4 {
            if guesses[row] != taken {
                self.misses[row] += 1;
                table.set(row, MISSES, self.misses[row]);
            }
        }
        if (last == 1) != taken {
            table.set(ONE_BIT, slot, if taken { 1 } else { 0 });
        }
        if counted(counter, taken) != counter {
            table.set(TWO_BIT, slot, counted(counter, taken));
        }
        if counted(by_history, taken) != by_history {
            table.set(HISTORY, self.history, counted(by_history, taken));
        }
        self.history = (self.history * 2 + if taken { 1 } else { 0 }) % SLOTS;
        guesses
    }

    fn misses(&self, row: usize) -> i64 {
        self.misses[row]
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let trace = branch_trace(&input["branches"], input["rounds"].as_usize(), &mut prng);
    let letters: String = trace.iter().map(|step| if step.1 { 'T' } else { 'N' }).collect();
    let outcomes = t.text("outcomes", letters);
    let mut table = t.table("predictors", &NAMES, &["0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"]);
    let chart = t.plot("accuracy", &NAMES, "branches seen", "percent right");
    let mut predictors = Predictors::new(&mut table);
    let mut shown: Option<i64> = None;
    let count = trace.len();
    for i in 0..count {
        let (pc, taken) = trace[i];
        outcomes.pointer("now", i);
        if shown != Some(pc) {
            shown = Some(pc);
            t.set("branch", format!("address {pc}, entry {}", pc % SLOTS));
        }
        predictors.branch(pc, taken);
        for row in 0..4 {
            chart.add(NAMES[row], i + 1, 100.0 * (i as i64 + 1 - predictors.misses(row)) as f64 / (i + 1) as f64);
        }
    }
    outcomes.pointer("now", -1);
    let wrong: Vec<String> = (0..4).map(|row| format!("{} {}", NAMES[row], predictors.misses(row))).collect();
    t.note(format!("Wrong guesses out of {count}: {}", wrong.join(", ")));
}
