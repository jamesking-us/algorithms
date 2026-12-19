//! Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.

use algoviz::prelude::*;

const NAMES: [&str; 3] = ["A", "B", "C"];

/// Move the top `discs` discs from `source` to `target`, resting discs on `spare` along the way.
fn hanoi(pegs: &mut TracedPegs, t: &Tracer, discs: i64, source: usize, target: usize, spare: usize) {
    if discs == 0 {
        return;
    }
    t.enter("hanoi", &[("discs", discs.into()), ("source", NAMES[source].into()), ("target", NAMES[target].into())]);
    // Clear the way: everything above the largest of these discs goes to the spare peg.
    hanoi(pegs, t, discs - 1, source, spare, target);
    pegs.move_disc(source, target);
    // Bring the smaller discs back on top of it.
    hanoi(pegs, t, discs - 1, spare, target, source);
    t.exit();
}

pub fn run(input: &Json, t: &Tracer) {
    let discs = input["discs"].as_i64();
    let mut pegs = t.pegs("towers", &NAMES, discs);
    hanoi(&mut pegs, t, discs, 0, 2, 1);
}
