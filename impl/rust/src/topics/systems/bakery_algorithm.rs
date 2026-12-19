//! Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
//! takes a number one larger than any it can see, then waits until every thread with a smaller
//! (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
//! a number. A seeded scheduler interleaves the threads one atomic step at a time.

use algoviz::prelude::*;

const CHOOSING: usize = 0; // columns of the shared table
const NUMBER: usize = 1;

/// Where each thread is in its loop.
#[derive(Clone, Copy, PartialEq)]
enum At {
    Outside,
    Reading,
    Taking,
    Chosen,
    WaitChoosing,
    WaitNumber,
    Inside,
    Done,
}

const MAX_STEPS: i64 = 400; // the scheduler stops here even if some thread has not finished

/// The next thread from j on that is not thread i itself.
fn after(i: usize, j: usize) -> usize {
    if j == i { j + 1 } else { j }
}

/// Does thread j, holding `other`, go before thread i, holding `mine`? Lower numbers go
/// first, and equal numbers are ordered by thread.
fn goes_first(other: i64, j: usize, mine: i64, i: usize) -> bool {
    other != 0 && (other < mine || (other == mine && j < i))
}

fn mark_row(shared: &TracedGrid, i: usize, state: &str) {
    shared.mark(i, CHOOSING, state);
    shared.mark(i, NUMBER, state);
}

/// Run n threads that each enter the critical section `rounds` times. Return the most threads
/// that were ever inside it at once.
fn simulate(n: usize, rounds: i64, seed: u64, use_choosing: bool, t: &Tracer) -> i64 {
    let names: Vec<String> = (0..n).map(|i| format!("T{i}")).collect();
    let mut shared = t.table("shared", &names, &["choosing", "number"]);
    let chart = t.plot("critical section", &["threads inside"], "step", "threads");
    for i in 0..n {
        shared.set(i, CHOOSING, 0);
        shared.set(i, NUMBER, 0);
    }
    let mut prng = Prng::new(seed);
    let mut at = vec![At::Outside; n];
    let mut j = vec![0usize; n]; // the thread each one is reading or waiting for
    let mut largest = vec![0i64; n]; // the largest number each has seen while choosing
    let mut entered = vec![0i64; n];
    let mut inside: i64 = 0;
    let mut most: i64 = 0;
    let mut running: Option<usize> = None;
    chart.add("threads inside", 0, 0);
    for step in 1..=MAX_STEPS {
        let ready: Vec<usize> = (0..n).filter(|&k| at[k] != At::Done).collect();
        if ready.is_empty() {
            break;
        }
        let i = ready[prng.next_int(ready.len())];
        if running != Some(i) {
            running = Some(i);
            t.set("running", &names[i]);
        }

        if at[i] == At::Outside {
            // the doorway: announce, then look at every number
            mark_row(&shared, i, "active");
            if use_choosing {
                shared.set(i, CHOOSING, 1);
            }
            largest[i] = 0;
            j[i] = after(i, 0);
            at[i] = At::Reading;
        } else if at[i] == At::Reading {
            let seen = shared.get(j[i], NUMBER);
            largest[i] = largest[i].max(seen);
            j[i] = after(i, j[i] + 1);
            if j[i] == n {
                at[i] = At::Taking;
            }
        } else if at[i] == At::Taking {
            let number = largest[i] + 1;
            shared.set(i, NUMBER, number);
            for k in 0..n {
                if k != i && shared.value(k, NUMBER) == number {
                    t.note(format!(
                        "{} takes number {number}, the same as {}: a tie goes to the lower thread",
                        names[i], names[k]
                    ));
                }
            }
            at[i] = At::Chosen;
        } else if at[i] == At::Chosen {
            // leave the doorway and start waiting for the others in turn
            if use_choosing {
                shared.set(i, CHOOSING, 0);
            }
            mark_row(&shared, i, "frontier");
            j[i] = after(i, 0);
            at[i] = if use_choosing { At::WaitChoosing } else { At::WaitNumber };
        } else if at[i] == At::WaitChoosing {
            if shared.get(j[i], CHOOSING) == 0 {
                at[i] = At::WaitNumber; // otherwise spin: j is still choosing
            }
        } else if at[i] == At::WaitNumber {
            let other = shared.get(j[i], NUMBER);
            if !goes_first(other, j[i], shared.value(i, NUMBER), i) {
                // otherwise spin: j goes first
                j[i] = after(i, j[i] + 1);
                at[i] = if use_choosing { At::WaitChoosing } else { At::WaitNumber };
                if j[i] == n {
                    // nobody goes first: enter
                    at[i] = At::Inside;
                    mark_row(&shared, i, "path");
                    chart.add("threads inside", step, inside);
                    inside += 1;
                    chart.add("threads inside", step, inside);
                    most = most.max(inside);
                    if inside > 1 {
                        t.note(format!(
                            "{inside} threads are in the critical section at once: mutual exclusion is broken"
                        ));
                    }
                }
            }
        } else if at[i] == At::Inside {
            // leave the critical section
            shared.set(i, NUMBER, 0);
            chart.add("threads inside", step, inside);
            inside -= 1;
            chart.add("threads inside", step, inside);
            entered[i] += 1;
            if entered[i] == rounds {
                at[i] = At::Done;
                mark_row(&shared, i, "done");
            } else {
                at[i] = At::Outside;
                mark_row(&shared, i, "idle");
            }
        }
    }
    t.set("most inside at once", most);
    most
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Choosing");
    t.legend("frontier", "Waiting");
    t.legend("path", "In critical section");
    t.legend("done", "Finished");
    simulate(
        input["threads"].as_usize(),
        input["rounds"].as_i64(),
        input["seed"].as_u64(),
        input["choosing"].as_bool(),
        t,
    );
}
