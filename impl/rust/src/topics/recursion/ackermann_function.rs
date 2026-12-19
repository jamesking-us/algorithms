//! Ackermann function: a total, computable function that grows faster than any primitive recursive one.

use algoviz::prelude::*;

/// Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is.
struct Ackermann<'a> {
    values: &'a mut TracedGrid, // values[m][n] = A(m, n), written each time a call returns it
    depth: &'a TracedPlot,
    t: &'a Tracer,
    calls: i64,
}

impl Ackermann<'_> {
    fn a(&mut self, m: i64, n: i64, level: i64) -> i64 {
        self.t.enter("A", &[("m", m.into()), ("n", n.into())]);
        self.calls += 1;
        self.t.set("calls", self.calls);
        self.depth.add("stack depth", self.calls, level);
        let result = if m == 0 {
            n + 1
        } else if n == 0 {
            self.a(m - 1, 1, level + 1)
        } else {
            let inner = self.a(m, n - 1, level + 1); // the inner call must finish before the outer can start
            self.a(m - 1, inner, level + 1)
        };
        self.values.set(m, n, result);
        self.t.exit();
        result
    }
}

/// A(m, n), untraced, keeping in widest the largest second argument of any call. It sizes the table.
fn widest_n(m: i64, n: i64, widest: &mut i64) -> i64 {
    *widest = (*widest).max(n);
    if m == 0 {
        return n + 1;
    }
    if n == 0 {
        return widest_n(m - 1, 1, widest);
    }
    let inner = widest_n(m, n - 1, widest);
    widest_n(m - 1, inner, widest)
}

pub fn run(input: &Json, t: &Tracer) {
    let m = input["m"].as_i64();
    let n = input["n"].as_i64();
    let mut widest = 0;
    widest_n(m, n, &mut widest);
    let rows: Vec<String> = (0..=m).map(|r| format!("m={r}")).collect();
    let cols: Vec<String> = (0..=widest).map(|c| c.to_string()).collect();
    let mut values = t.table("values", &rows, &cols);
    let depth = t.plot("depth", &["stack depth"], "call", "depth");
    let mut ackermann = Ackermann { values: &mut values, depth: &depth, t, calls: 0 };
    let result = ackermann.a(m, n, 1);
    values.mark(m, n, "done");
    t.set("A", result);
}
