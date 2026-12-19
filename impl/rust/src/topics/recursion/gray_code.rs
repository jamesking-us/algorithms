//! Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.

use algoviz::prelude::*;

/// Fill the first 2^bits rows of the last `bits` columns with the Gray code of that many bits.
///
/// The code for `bits` is the code for `bits - 1` with a 0 in front, followed by the same code
/// in reverse order with a 1 in front.
fn reflect_and_prefix(codes: &mut TracedGrid, t: &Tracer, bits: usize) {
    t.enter("gray", &[("bits", bits.into())]);
    if bits > 0 {
        reflect_and_prefix(codes, t, bits - 1);
        let n = codes.cols() - 2; // the last two columns hold numbers, not bits
        let half = 1 << (bits - 1);
        let low = n - bits + 1; // the columns already filled, low..n-1
        for r in half..2 * half {
            // Reflect: row r is a copy of the row the same distance above the middle line.
            let mirror = 2 * half - 1 - r;
            for c in low..n {
                let bit = codes.get(mirror, c);
                codes.set(r, c, bit);
            }
        }
        for r in 0..2 * half {
            codes.set(r, n - bits, if r < half { 0 } else { 1 }); // prefix: 0 on the old half, 1 on the mirror
        }
    }
    t.exit();
}

/// Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed.
fn check_with_formula(codes: &mut TracedGrid) {
    let n = codes.cols() - 2;
    let mut previous = 0; // the code in the row above
    for i in 0..codes.rows() {
        let mut value = 0;
        for c in 0..n {
            let bit = codes.get(i, c);
            value = 2 * value + bit;
        }
        codes.set(i, n, value);
        codes.set(i, n + 1, i ^ (i >> 1));
        if i > 0 {
            let mut changed = value ^ previous; // a single bit: the one that differs from the row above
            let mut column = n - 1;
            while changed > 1 {
                changed >>= 1;
                column -= 1;
            }
            codes.mark(i, column, "path");
        }
        previous = value;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let n = input["bits"].as_usize();
    let rows: Vec<String> = (0..1usize << n).map(|i| i.to_string()).collect();
    let mut cols: Vec<String> = (0..n).map(|c| format!("b{}", n - 1 - c)).collect();
    cols.push("code".to_string()); // the code read as a number
    cols.push("xor".to_string()); // and i XOR (i >> 1)
    let mut codes = t.table("codes", &rows, &cols);
    t.legend("path", "The bit that changed");
    reflect_and_prefix(&mut codes, t, n);
    check_with_formula(&mut codes);
}
