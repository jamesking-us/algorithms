//! Monotonic queue: a deque of positions whose values decrease from front to back. It gives the
//! maximum of every window of k consecutive values in one pass, at a constant cost per value on average.

use algoviz::prelude::*;

/// Write the maximum of values[s..s+k-1] into maximum[s] for every start s.
///
/// The deque holds, in deque[front..back-1], positions inside the window whose values decrease
/// from front to back. Each one is the maximum of some window still to come; a value that is beaten
/// by a newer one to its right never can be, so it leaves from the back. The front is therefore the
/// maximum of the current window, and it leaves once the window has slid past it.
fn sliding_maximum(values: &TracedArray, k: i64, deque: &mut TracedArray, maximum: &mut TracedArray) {
    let mut front: i64 = 0; // deque[front] is the position of the current maximum
    let mut back: i64 = 0; // one past the last position in the deque
    for i in 0..values.size() as i64 {
        values.range("window", 0.max(i - k + 1), i);
        // The window lost position i - k: if that was the front, it goes.
        if front < back {
            let first = deque.get(front);
            if first <= i - k {
                values.mark(first, "idle");
                front += 1;
                deque.range("deque", front, back - 1);
            }
        }
        // Values not greater than the new one can never be a maximum again.
        while front < back {
            let last = deque.get(back - 1);
            if values.less(i, last) {
                break;
            }
            values.mark(last, "rejected");
            back -= 1;
            deque.range("deque", front, back - 1);
        }
        deque.set(back, i);
        back += 1;
        deque.range("deque", front, back - 1);
        values.mark(i, "frontier");
        if i >= k - 1 {
            let first = deque.get(front);
            let best = values.get(first);
            maximum.set(i - k + 1, best);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In the deque");
    t.legend("rejected", "Beaten");
    let k = input["k"].as_i64();
    let values = input["values"].as_i64_vec();
    let n = values.len() as i64;
    let array = t.array("values", values);
    let mut deque = t.array("deque", vec![0; n as usize]); // each position enters once
    deque.extent(0, n);
    let windows = 0.max(n - k + 1);
    let mut maximum = t.array("maximum", vec![0; windows as usize]);
    maximum.extent(0, windows);
    t.set("k", k);
    sliding_maximum(&array, k, &mut deque, &mut maximum);
}
