//! Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//!
//! First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.

use algoviz::prelude::*;

/// Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat.
fn simulate(people: &mut TracedNodes, n: i64, k: i64, removed: &mut TracedList<i64>) -> i64 {
    let mut tail = people.create(0);
    people.set_next(tail, tail); // one person alone is a ring
    people.pointer("tail", tail);
    for seat in 1..n {
        let person = people.create(seat);
        let first = people.next(tail);
        people.set_next(person, first);
        people.set_next(tail, person);
        tail = person;
        people.pointer("tail", tail);
    }

    let mut prev = tail; // counting starts at the person after prev
    people.pointer("prev", prev);
    for _round in 0..n - 1 {
        for _step in 0..k - 1 {
            prev = people.next(prev).unwrap(); // these people count and stay
            people.pointer("prev", prev);
        }
        let victim = people.next(prev).unwrap(); // the k-th person leaves
        people.mark(victim, "rejected");
        let seat = people.value(victim);
        removed.append(seat);
        let after = people.next(victim);
        people.set_next(prev, after);
        if victim == tail {
            tail = prev;
            people.pointer("tail", tail);
        }
        people.free(victim);
    }
    people.drop("prev");
    people.mark(tail, "done");
    people.value(tail)
}

/// The survivor's seat in a circle of n, counting seats from where the counting starts.
fn josephus(survivor: &mut TracedGrid, t: &Tracer, n: i64, k: i64) -> i64 {
    t.enter("josephus", &[("n", n.into()), ("k", k.into())]);
    let mut position = 0; // with n == 1 the only person survives
    if n > 1 {
        // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
        // in a circle of n - 1: the answer for n - 1, shifted by k.
        position = (josephus(survivor, t, n - 1, k) + k) % n;
    }
    survivor.set(0, n - 1, position);
    t.exit();
    position
}

pub fn run(input: &Json, t: &Tracer) {
    let n = input["n"].as_i64();
    let k = input["k"].as_i64();
    t.legend("rejected", "Leaving");
    t.legend("done", "Survivor");
    let mut people = t.nodes("circle", "list");
    let mut removed = t.list("removed");
    let seat = simulate(&mut people, n, k, &mut removed);
    t.set("simulation", seat);

    let columns: Vec<String> = (1..=n).map(|m| m.to_string()).collect();
    let mut survivor = t.table("J", &["J(n)"], &columns);
    let position = josephus(&mut survivor, t, n, k);
    survivor.mark(0, n - 1, "done");
    t.set("recurrence", position);
}
