//! Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.

use algoviz::prelude::*;

/// How many decimal digits x has. Zero has one.
fn digits(mut x: i64) -> i64 {
    let mut count = 1;
    while x >= 10 {
        x /= 10;
        count += 1;
    }
    count
}

/// Ten to the power `exponent`.
fn power_of_ten(exponent: i64) -> i64 {
    let mut power = 1;
    for _ in 0..exponent {
        power *= 10;
    }
    power
}

/// x with a bar before its last `half` digits: 1234 with half 2 is 12|34.
fn split_text(x: i64, half: i64) -> String {
    let low = (x % power_of_ten(half)).to_string();
    format!("{}|{}{}", x / power_of_ten(half), "0".repeat(half as usize - low.len()), low)
}

/// One multiplication, drawn as the tree of the calls it makes.
struct Karatsuba<'a> {
    t: &'a Tracer,
    calls: TracedNodes,
    multiplications: i64, // how many products of two single digits have been needed
}

impl<'a> Karatsuba<'a> {
    fn new(t: &'a Tracer) -> Karatsuba<'a> {
        Karatsuba { t, calls: t.nodes("calls", "tree"), multiplications: 0 }
    }

    /// Return x times y. Neither may be negative, and both must be below 10^8.
    ///
    /// The call hangs its node under `parent`, as child number `part`.
    fn multiply(&mut self, x: i64, y: i64, parent: Option<Node>, part: &str) -> i64 {
        if x == 0 || y == 0 {
            return 0; // nothing to multiply, so nothing is drawn
        }
        self.t.enter("multiply", &[("x", x.into()), ("y", y.into())]);
        let size = digits(x).max(digits(y));
        if size == 1 {
            let node = self.calls.create_labelled(1, &format!("{x}×{y}"));
            if let Some(parent) = parent {
                self.calls.set_child(parent, part, node);
            }
            let product = x * y; // the base case: one multiplication of two digits
            self.multiplications += 1;
            self.calls.note(node, product.to_string());
            self.calls.mark(node, "done");
            self.t.set("multiplications", self.multiplications);
            self.t.exit();
            return product;
        }

        let node = self.calls.create(size);
        if let Some(parent) = parent {
            self.calls.set_child(parent, part, node);
        }
        let half = size / 2;
        let scale = power_of_ten(half);
        let (a, b) = (x / scale, x % scale); // x = a·scale + b
        let (c, d) = (y / scale, y % scale); // y = c·scale + d
        self.calls.note(node, format!("{} × {}", split_text(x, half), split_text(y, half)));
        self.calls.mark(node, "active");
        let high = self.multiply(a, c, Some(node), "1");
        let low = self.multiply(b, d, Some(node), "2");
        // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
        let mut cross = self.multiply((a - b).abs(), (c - d).abs(), Some(node), "3");
        if (a < b) != (c < d) {
            cross = -cross; // the two differences have opposite signs
        }
        let middle = high + low - cross;
        let product = high * scale * scale + middle * scale + low;
        let sign = if cross >= 0 { "−" } else { "+" };
        self.t.note(format!(
            "{} × {} = {} × {} + ({} + {} {} {}) × {} + {}",
            x,
            y,
            high,
            scale * scale,
            high,
            low,
            sign,
            cross.abs(),
            scale,
            low
        ));
        self.calls.note(node, product.to_string());
        self.calls.mark(node, "done");
        self.t.exit();
        product
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let x = input["x"].as_i64();
    let y = input["y"].as_i64();
    t.set("schoolbook multiplications", digits(x) * digits(y));
    let mut karatsuba = Karatsuba::new(t);
    let product = karatsuba.multiply(x, y, None, "");
    t.set("product", product.to_string());
}
