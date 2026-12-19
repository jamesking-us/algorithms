//! Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
//! to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
//! chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
//! finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
//! certain elements in a certain order.

use algoviz::prelude::*;

/// Stand-in for running the program: it fails when the elements of `trigger` all occur in the input, in
/// that order, with anything in between.
fn fails(candidate: &[String], trigger: &[String]) -> bool {
    let mut matched = 0;
    for element in candidate {
        if matched < trigger.len() && *element == trigger[matched] {
            matched += 1;
        }
    }
    matched == trigger.len()
}

fn columns(count: usize) -> Vec<String> {
    let mut labels: Vec<String> = (0..count).map(|i| (i + 1).to_string()).collect();
    labels.push("fails?".to_string());
    labels
}

struct Reducer {
    elements: Vec<String>,
    trigger: Vec<String>,
    t: Tracer,
    table: TracedGrid,
    verdict: usize, // the column that says whether the program failed
    tests: i64,
    passed: Vec<Vec<usize>>, // the inputs already seen to pass, which need no second run
    smallest: usize,         // the row of the smallest failing input so far
}

impl Reducer {
    fn new(elements: Vec<String>, trigger: Vec<String>, t: &Tracer) -> Reducer {
        let table = t.table("tests", NO_LABELS, &columns(elements.len()));
        let verdict = elements.len();
        Reducer { elements, trigger, t: t.clone(), table, verdict, tests: 0, passed: Vec::new(), smallest: 0 }
    }

    /// Mark the smallest failing input: the latest test that failed.
    fn mark_smallest(&self, kept: &[usize]) {
        for &i in kept {
            self.table.mark(self.smallest, i, "done");
        }
        self.table.mark(self.smallest, self.verdict, "done");
    }

    /// Run the program on the elements numbered in `kept`, a part of the `current` input, and add the
    /// test to the table. Return true if the program still fails. An input that has passed before is not
    /// run again.
    fn test(&mut self, label: &str, kept: &[usize], current: &[usize]) -> bool {
        if self.passed.iter().any(|p| p == kept) {
            return false;
        }
        let row = self.table.add_labelled_row(label);
        let mut at = 0;
        let mut candidate = Vec::new();
        for &i in current {
            if at < kept.len() && kept[at] == i {
                self.table.set_text(row, i, &self.elements[i]);
                candidate.push(self.elements[i].clone());
                at += 1;
            } else {
                self.table.mark(row, i, "rejected");
            }
        }
        let failed = fails(&candidate, &self.trigger);
        self.tests += 1;
        self.t.set("tests run", self.tests);
        self.table.set_text(row, self.verdict, if failed { "yes" } else { "no" });
        self.table.mark(row, self.verdict, if failed { "target" } else { "visited" });
        if failed {
            self.smallest = row;
            self.t.set("smallest failing", kept.len());
        } else {
            self.passed.push(kept.to_vec());
        }
        failed
    }

    /// Reduce the input to elements that are all needed. Return their numbers; removing any one of them
    /// makes the failure go away.
    fn ddmin(&mut self) -> Vec<usize> {
        let mut current: Vec<usize> = (0..self.verdict).collect();
        let mut pieces = 2; // how many chunks the input is cut into
        while current.len() >= 2 {
            let size = current.len();
            let mut chunks: Vec<Vec<usize>> = Vec::new();
            for k in 0..pieces {
                chunks.push(current[k * size / pieces..(k + 1) * size / pieces].to_vec());
            }
            let mut reduced = false;
            for k in 0..pieces {
                // does one chunk fail alone?
                let chunk = &chunks[k];
                if self.test(&format!("only {} of {pieces}", k + 1), chunk, &current) {
                    current = chunk.clone();
                    pieces = 2;
                    reduced = true;
                    break;
                }
            }
            if !reduced && pieces > 2 {
                // does the input fail without one chunk? (With two chunks that is the other chunk.)
                for k in 0..pieces {
                    let chunk = &chunks[k];
                    let mut rest = Vec::new();
                    for &i in &current {
                        if !chunk.contains(&i) {
                            rest.push(i);
                        }
                    }
                    if self.test(&format!("drop {} of {pieces}", k + 1), &rest, &current) {
                        current = rest;
                        pieces -= 1;
                        reduced = true;
                        break;
                    }
                }
            }
            if !reduced {
                if pieces >= current.len() {
                    break; // every chunk is one element, and none can go
                }
                pieces = (2 * pieces).min(current.len());
            }
        }
        current
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Left out of this test");
    t.legend("target", "Still fails: keep this input");
    t.legend("visited", "Passes: put it back");
    t.legend("done", "Smallest failing input");
    let elements = input["elements"].as_string_vec();
    let count = elements.len();
    let mut reducer = Reducer::new(elements, input["trigger"].as_string_vec(), t);
    let everything: Vec<usize> = (0..count).collect();
    if !reducer.test("input", &everything, &everything) {
        t.note("The program passes on this input: there is no failure to reduce");
        return;
    }
    let smallest = reducer.ddmin();
    reducer.mark_smallest(&smallest);
    t.note(format!(
        "Reduced from {count} elements to {}: the program passes if any one more is removed. That took {} tests",
        smallest.len(),
        reducer.tests
    ));
}
