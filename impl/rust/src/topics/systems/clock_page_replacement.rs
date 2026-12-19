//! Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
//! that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
//! page whose bit is already clear.

use algoviz::prelude::*;

/// The faults LRU takes on the same references, for comparison. Untraced.
fn lru_faults(references: &[i64], frame_count: usize) -> i64 {
    let mut recent: Vec<i64> = Vec::new(); // least recently used first
    let mut faults = 0;
    for &page in references {
        if let Some(found) = recent.iter().position(|&p| p == page) {
            recent.remove(found);
        } else {
            faults += 1;
            if recent.len() == frame_count {
                recent.remove(0);
            }
        }
        recent.push(page);
    }
    faults
}

/// Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
/// references can be shown as a string of digits. Return the number of faults.
fn clock(references: &[i64], frame_count: usize, t: &Tracer) -> i64 {
    let mut digits = String::new();
    for page in references {
        digits += &page.to_string();
    }
    let trace = t.text("references", digits);
    let mut frames = t.array("frames", vec![0i64; frame_count]);
    let mut bits = t.array("reference bits", vec![0i64; frame_count]);
    frames.extent(0, frame_count); // every frame starts empty
    bits.extent(0, frame_count);
    let mut hand = 0;
    let mut loaded = 0;
    let mut faults = 0;
    frames.pointer("hand", hand);
    bits.pointer("hand", hand);
    for now in 0..references.len() {
        trace.pointer("now", now);
        let page = trace.get(now) as i64 - '0' as i64;
        let mut frame: Option<usize> = None;
        for f in 0..loaded {
            if frames.peek(f) == page {
                frame = Some(f);
                break;
            }
        }
        if let Some(frame) = frame {
            bits.set(frame, 1); // a hit only sets the bit: no list to reorder, unlike LRU
            trace.mark(now, "target");
            continue;
        }

        faults += 1;
        t.set("faults", faults);
        trace.mark(now, "frontier");
        if loaded < frame_count {
            loaded += 1; // an empty frame is still free: the hand is on it
        } else {
            while bits.get(hand) == 1 {
                bits.set(hand, 0); // a second chance: clear the bit and move on
                hand = (hand + 1) % frame_count;
                frames.pointer("hand", hand);
                bits.pointer("hand", hand);
            }
            t.note(format!("Evict page {}: its reference bit is clear", frames.peek(hand)));
        }
        frames.set(hand, page);
        bits.set(hand, 1);
        hand = (hand + 1) % frame_count;
        frames.pointer("hand", hand);
        bits.pointer("hand", hand);
    }
    trace.pointer("now", -1);
    faults
}

pub fn run(input: &Json, t: &Tracer) {
    let references = input["references"].as_i64_vec();
    let frame_count = input["frames"].as_usize();
    t.set("LRU faults", lru_faults(&references, frame_count));
    clock(&references, frame_count, t);
}
