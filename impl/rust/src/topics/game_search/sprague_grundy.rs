//! Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
//! heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
//! move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
//! numbers is 0.

use algoviz::prelude::*;

/// The Grundy number of every heap size from 0 to `largest`. Row n of the `reached` table
/// shows which Grundy numbers the moves from a heap of n reach, and by which move.
fn grundy_numbers(moves: &[i64], largest: i64, t: &Tracer) -> TracedArray {
    let mut grundy = t.array("grundy", vec![0; (largest + 1) as usize]);
    // A heap has at most moves.len() options, so its Grundy number is at most moves.len().
    let options = moves.len();
    let rows: Vec<String> = (0..=largest).map(|n| n.to_string()).collect();
    let cols: Vec<String> = (0..=options).map(|g| g.to_string()).collect();
    let mut reached = t.table("reached", &rows, &cols);
    for n in 0..=largest {
        grundy.pointer("n", n);
        let mut seen = vec![false; options + 1];
        for &s in moves {
            if s <= n {
                let g = grundy.get(n - s) as usize; // the heap left after taking s
                if !seen[g] {
                    seen[g] = true;
                    reached.set_text(n, g, &format!("-{s}"));
                }
            }
        }
        let mut mex = 0;
        while seen[mex] {
            mex += 1;
        }
        reached.mark(n, mex, "target");
        grundy.set(n, mex);
        if mex == 0 {
            grundy.mark(n, "rejected"); // every move from here reaches a heap with Grundy number > 0
        }
    }
    grundy.pointer("n", -1);
    grundy
}

/// XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0
/// and return the heap it was made on; otherwise return None: every move loses.
fn winning_move(moves: &[i64], heaps: &mut TracedArray, grundy: &TracedArray, t: &Tracer) -> Option<usize> {
    let mut total = 0;
    for i in 0..heaps.size() {
        let size = heaps.get(i);
        let g = grundy.get(size);
        total ^= g;
        t.set("XOR", total);
    }
    if total == 0 {
        t.note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost");
        return None;
    }
    for i in 0..heaps.size() {
        let size = heaps.peek(i);
        let g = grundy.peek(size);
        let want = g ^ total; // the Grundy number this heap must have to make the XOR 0
        if want < g {
            // the mex property guarantees a move to every smaller Grundy number
            for &s in moves {
                if s <= size && grundy.get(size - s) == want {
                    heaps.set(i, size - s);
                    heaps.mark(i, "path");
                    t.set("XOR", 0);
                    t.note(format!(
                        "Take {s} from heap {i}: its Grundy number goes from {g} to {want} and the XOR to 0"
                    ));
                    return Some(i);
                }
            }
        }
    }
    None // unreachable when the XOR is not 0
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Mex");
    t.legend("rejected", "Lost for the mover");
    t.legend("path", "Winning move");
    let moves = input["moves"].as_i64_vec();
    let sizes = input["heaps"].as_i64_vec();
    let mut heaps = t.array("heaps", sizes.clone());
    let grundy = grundy_numbers(&moves, *sizes.iter().max().unwrap(), t);
    winning_move(&moves, &mut heaps, &grundy, t);
}
