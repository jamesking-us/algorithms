//! Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
//! for every position, the next greater value to its right, or the largest rectangle under a histogram.

use algoviz::prelude::*;

/// Write into `answer` the first value to the right of each position that is greater than it,
/// or -1 if there is none.
///
/// The stack holds the positions still waiting for their answer. Their values never increase from
/// the bottom to the top, so a new value that beats the top has found the answer for it, and may
/// go on to beat the positions below it too.
fn next_greater(values: &TracedArray, answer: &mut TracedArray, stack: &mut TracedStack<i64>) {
    for i in 0..values.size() as i64 {
        values.pointer("i", i);
        while !stack.is_empty() && values.less(stack.top(), i) {
            let j = stack.pop();
            let value = values.get(i);
            answer.set(j, value);
            values.mark(j, "done");
        }
        stack.push(i);
        values.mark(i, "frontier");
    }
    values.pointer("i", -1);
    // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
    while !stack.is_empty() {
        let j = stack.pop();
        values.mark(j, "rejected");
    }
}

/// The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
///
/// The stack holds positions whose heights never decrease from the bottom to the top. When a
/// lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
/// from just after the bar below it on the stack to just before i: that is as far as it reaches.
fn largest_rectangle(heights: &TracedArray, stack: &mut TracedStack<i64>, t: &Tracer) -> i64 {
    let n = heights.size() as i64;
    let mut best = 0;
    let mut best_lo = 0;
    let mut best_hi = -1;
    for i in 0..=n {
        heights.pointer("i", if i < n { i } else { -1 });
        // Past the last bar comes an imaginary bar of height 0, lower than all of them.
        while !stack.is_empty() && (i == n || heights.less(i, stack.top())) {
            let top = stack.pop();
            let height = heights.get(top);
            let left = if stack.is_empty() { 0 } else { stack.top() + 1 };
            let area = height * (i - left);
            heights.mark(top, "done");
            heights.range("rectangle", left, i - 1);
            t.set("area", format!("{height} x {} = {area}", i - left));
            if area > best {
                best = area;
                best_lo = left;
                best_hi = i - 1;
                t.set("best", best);
            }
        }
        if i < n {
            stack.push(i);
            heights.mark(i, "frontier");
        }
    }
    heights.range("rectangle", best_lo, best_hi);
    t.set("area", Json::Null);
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["values"].as_i64_vec();
    if input["problem"].as_str() == "histogram" {
        t.legend("frontier", "On the stack");
        t.legend("done", "Measured");
        let heights = t.array("heights", values);
        let mut stack = t.stack::<i64>("stack");
        t.set("best", 0);
        let best = largest_rectangle(&heights, &mut stack, t);
        t.note(format!("The largest rectangle has area {best}"));
    } else {
        t.legend("frontier", "Waiting");
        t.legend("done", "Answered");
        t.legend("rejected", "Nothing greater");
        let n = values.len();
        let array = t.array("values", values);
        let mut answer = t.array("next greater", vec![-1; n]);
        let mut stack = t.stack::<i64>("stack");
        next_greater(&array, &mut answer, &mut stack);
    }
}
