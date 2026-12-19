//! Property-based testing and shrinking: instead of hand-picked examples, state a property that must
//! hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
//! variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
//! left is a small counterexample that shows the bug with nothing else in the way.

use algoviz::prelude::*;

/// Meant to return the largest element. The loop stops one short, so it never looks at the last.
fn largest_skipping_last(xs: &[i64]) -> i64 {
    let mut best = xs[0];
    let mut i = 1;
    while i + 1 < xs.len() {
        if xs[i] > best {
            best = xs[i];
        }
        i += 1;
    }
    best
}

/// Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
/// anything after the third is left out.
fn sum_of_first_three(xs: &[i64]) -> i64 {
    let mut buffer = [0; 3];
    for (slot, &x) in buffer.iter_mut().zip(xs) {
        *slot = x;
    }
    let mut total = 0;
    for x in buffer {
        total += x;
    }
    total
}

/// Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
/// has already placed, so repeated values are lost.
fn sort_dropping_repeats(xs: &[i64]) -> Vec<i64> {
    let mut out: Vec<i64> = Vec::new();
    for &x in xs {
        let mut at = 0;
        while at < out.len() && out[at] < x {
            at += 1;
        }
        if at == out.len() || out[at] != x {
            out.insert(at, x);
        }
    }
    out
}

/// The property of each function under test. True if it holds for this input.
fn holds(function: &str, xs: &[i64]) -> bool {
    if function == "largest" {
        let result = largest_skipping_last(xs);
        for &x in xs {
            if result < x {
                return false; // the largest is at least every element
            }
        }
        return true;
    }
    if function == "sum" {
        let reversed: Vec<i64> = xs.iter().rev().copied().collect();
        return sum_of_first_three(xs) == sum_of_first_three(&reversed); // a sum does not depend on the order
    }
    sort_dropping_repeats(xs).len() == xs.len() // sorting keeps every element
}

/// A list as it is written: [3, 0, 7].
fn show(xs: &[i64]) -> String {
    let parts: Vec<String> = xs.iter().map(i64::to_string).collect();
    format!("[{}]", parts.join(", "))
}

fn columns(width: usize) -> Vec<String> {
    let mut labels: Vec<String> = (0..width).map(|c| c.to_string()).collect();
    labels.push("holds?".to_string());
    labels
}

struct Search {
    function: String,
    t: Tracer,
    table: TracedGrid,
    verdict: usize, // the column that says whether the property held
    tried: i64,
    last_failing: Option<usize>, // the row of the latest candidate that failed
}

impl Search {
    fn new(function: &str, width: usize, t: &Tracer) -> Search {
        let table = t.table("candidates", NO_LABELS, &columns(width));
        Search { function: function.to_string(), t: t.clone(), table, verdict: width, tried: 0, last_failing: None }
    }

    /// Mark the latest candidate that failed: nothing smaller was found.
    fn mark_smallest(&self) {
        self.table.mark(self.last_failing.expect("nothing failed"), self.verdict, "done");
    }

    /// Run the property on a candidate and add it to the table. Return true if the property FAILS.
    fn fails(&mut self, label: &str, xs: &[i64]) -> bool {
        self.tried += 1;
        let row = self.table.add_labelled_row(label);
        for (c, &x) in xs.iter().enumerate() {
            self.table.set(row, c, x);
        }
        let ok = holds(&self.function, xs);
        self.table.set_text(row, self.verdict, if ok { "yes" } else { "no" });
        self.table.mark(row, self.verdict, if ok { "visited" } else { "target" });
        if !ok {
            self.last_failing = Some(row);
        }
        !ok
    }

    /// Try random lists until one breaks the property. Return it, or nothing if `tests` lists all pass.
    fn generate(&mut self, tests: i64, max_length: i64, max_value: i64, prng: &mut Prng) -> Option<Vec<i64>> {
        for test in 1..=tests {
            let length = 1 + prng.next_int(max_length);
            let mut xs = Vec::new();
            for _ in 0..length {
                xs.push(prng.next_int(max_value + 1));
            }
            if self.fails(&format!("test {test}"), &xs) {
                return Some(xs);
            }
        }
        None
    }

    /// Make a failing input smaller, one accepted step at a time, until no step keeps it failing.
    fn shrink(&mut self, mut xs: Vec<i64>) -> Vec<i64> {
        let mut step = 0;
        let mut improved = true;
        while improved {
            improved = false;
            let mut i = 0;
            while i < xs.len() && xs.len() > 1 {
                // first try leaving each element out
                step += 1;
                let mut candidate = xs.clone();
                candidate.remove(i);
                if self.fails(&format!("drop {step}"), &candidate) {
                    xs = candidate;
                    improved = true;
                    self.t.set("smallest failing", show(&xs));
                } else {
                    i += 1;
                }
            }
            for i in 0..xs.len() {
                // then try halving each number, for as long as that keeps failing
                while xs[i] > 0 {
                    step += 1;
                    let mut candidate = xs.clone();
                    candidate[i] = xs[i] / 2;
                    if !self.fails(&format!("halve {step}"), &candidate) {
                        break;
                    }
                    xs = candidate;
                    improved = true;
                    self.t.set("smallest failing", show(&xs));
                }
            }
        }
        xs
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Fails: kept");
    t.legend("visited", "Holds: discarded");
    t.legend("done", "Smallest found");
    let max_length = input["max_length"].as_i64();
    let tests = input["tests"].as_i64();
    let mut search = Search::new(input["function"].as_str(), max_length as usize, t);
    let mut prng = Prng::new(input["seed"].as_u64());
    let failing = search.generate(tests, max_length, input["max_value"].as_i64(), &mut prng);
    let Some(failing) = failing else {
        t.note(format!(
            "All {tests} random lists satisfy the property. That is no proof: the generator may never produce the \
             input that breaks it"
        ));
        return;
    };
    t.set("smallest failing", show(&failing));
    t.note(format!(
        "Test {} breaks the property with {}. Now shrink it: keep any smaller list that still fails",
        search.tried,
        show(&failing)
    ));
    let smallest = search.shrink(failing);
    search.mark_smallest();
    t.note(format!(
        "No smaller variant of {} fails: it is the counterexample to report, after {} lists tried",
        show(&smallest),
        search.tried
    ));
}
