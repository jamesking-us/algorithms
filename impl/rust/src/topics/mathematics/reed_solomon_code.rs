//! Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
//! degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
//! of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
//! interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.

use algoviz::prelude::*;

// rows of the symbols table
const SENT: usize = 0;
const RECEIVED: usize = 1;
const DECODED: usize = 2;
// columns of the interpolation table
const X: usize = 0;
const Y: usize = 1;
const NUMERATOR: usize = 2;
const DENOMINATOR: usize = 3;
const INVERSE: usize = 4;
const TERM: usize = 5;

#[derive(PartialEq)]
enum Status {
    Ok,
    TooFew,
    Inconsistent,
}

/// The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.
fn inverse(a: i64, p: i64) -> i64 {
    let (mut r_old, mut r) = (a, p);
    let (mut s_old, mut s) = (1, 0); // r_old = s_old * a (mod p) and r = s * a (mod p) throughout
    while r != 0 {
        let q = r_old / r;
        let r_next = r_old - q * r;
        r_old = r;
        r = r_next;
        let s_next = s_old - q * s;
        s_old = s;
        s = s_next;
    }
    (s_old.rem_euclid(p) + p).rem_euclid(p)
}

fn numbered(prefix: &str, from: i64, count: i64) -> Vec<String> {
    let mut labels = Vec::new();
    for i in 0..count {
        labels.push(format!("{prefix}{}", from + i));
    }
    labels
}

/// One block of n symbols modulo p, of which the first k are the data.
struct ReedSolomon {
    p: i64,
    k: i64,
    n: i64,
    t: Tracer,
    symbols: TracedGrid,
    work: TracedGrid,
    xs: Vec<i64>, // the k points the polynomial is being drawn through
    ys: Vec<i64>,
}

impl ReedSolomon {
    fn new(p: i64, k: i64, n: i64, t: &Tracer) -> ReedSolomon {
        ReedSolomon {
            p,
            k,
            n,
            t: t.clone(),
            symbols: t.table("symbols", &["sent", "received", "decoded"], &numbered("x=", 0, n)),
            work: t.table(
                "interpolation",
                &numbered("point ", 1, k),
                &["x", "y", "numerator", "denominator", "inverse", "term"],
            ),
            xs: Vec::new(),
            ys: Vec::new(),
        }
    }

    /// The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1.
    fn encode(&mut self, data: &[i64]) -> Vec<i64> {
        for x in 0..self.k {
            self.symbols.set(SENT, x, data[x as usize]);
        }
        let first: Vec<i64> = (0..self.k).collect();
        self.use_points(SENT, &first);
        for x in self.k..self.n {
            let value = self.evaluate(x);
            self.symbols.set(SENT, x, value);
        }
        let mut sent = Vec::new();
        for x in 0..self.n {
            sent.push(self.symbols.value(SENT, x));
        }
        sent
    }

    /// Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced.
    fn transmit(&mut self, erased: &[i64], corrupted: &[(i64, i64)]) {
        for x in 0..self.n {
            if erased.contains(&x) {
                self.symbols.set_text(RECEIVED, x, "?");
                self.symbols.mark(RECEIVED, x, "frontier");
            } else {
                self.symbols.set(RECEIVED, x, self.symbols.value(SENT, x));
            }
        }
        for &(x, value) in corrupted {
            self.symbols.set(RECEIVED, x, value);
            self.symbols.mark(RECEIVED, x, "target");
        }
    }

    /// Rebuild the data from the symbols that arrived. The data is empty when too few symbols arrived, and not to
    /// be trusted when the symbols are inconsistent.
    fn decode(&mut self, erased: &[i64]) -> (Status, Vec<i64>) {
        let mut survivors = Vec::new();
        for x in 0..self.n {
            if !erased.contains(&x) {
                survivors.push(x);
            }
        }
        let arrived = survivors.len() as i64;
        let k = self.k;
        if arrived < k {
            self.t.note(format!(
                "Only {arrived} symbols arrived, and {k} are needed. Through {arrived} points there are many polynomials of degree below {k}: the data cannot be recovered"
            ));
            return (Status::TooFew, Vec::new());
        }
        let used = survivors[..k as usize].to_vec();
        let spare = survivors[k as usize..].to_vec();
        self.use_points(RECEIVED, &used);
        for x in 0..k {
            if let Some(at) = used.iter().position(|&u| u == x) {
                self.symbols.set(DECODED, x, self.ys[at]);
            } else {
                let value = self.evaluate(x);
                self.symbols.set(DECODED, x, value);
                self.symbols.mark(DECODED, x, "done");
            }
        }
        // Every further symbol that arrived must lie on the same polynomial.
        let mut consistent = true;
        for x in spare {
            let value = self.evaluate(x);
            self.symbols.set(DECODED, x, value);
            let received = self.symbols.get(RECEIVED, x);
            if value == received {
                self.symbols.mark(DECODED, x, "visited");
            } else {
                self.symbols.mark(DECODED, x, "path");
                consistent = false;
            }
        }
        let mut data = Vec::new();
        for x in 0..k {
            data.push(self.symbols.value(DECODED, x));
        }
        if !consistent {
            self.t.note(format!(
                "The symbols that arrived do not lie on one polynomial of degree below {k}: at least one is wrong. Finding which one takes more machinery than interpolation"
            ));
            return (Status::Inconsistent, data);
        }
        (Status::Ok, data)
    }

    /// Take the symbols of `row` at the k positions `xs` as the points that fix the polynomial.
    fn use_points(&mut self, row: usize, xs: &[i64]) {
        self.xs = xs.to_vec();
        self.ys.clear();
        for (j, &x) in xs.iter().enumerate() {
            let y = self.symbols.get(row, x);
            self.ys.push(y);
            self.work.set(j, X, x);
            self.work.set(j, Y, y);
        }
    }

    /// The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula:
    /// the sum over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
    fn evaluate(&mut self, x: i64) -> i64 {
        let p = self.p;
        let k = self.k as usize;
        let mut total = 0;
        for j in 0..k {
            let mut numerator = 1;
            let mut denominator = 1;
            for m in 0..k {
                if m != j {
                    numerator = (numerator * (x - self.xs[m] + p).rem_euclid(p)).rem_euclid(p);
                    denominator = (denominator * (self.xs[j] - self.xs[m] + p).rem_euclid(p)).rem_euclid(p);
                }
            }
            let inv = inverse(denominator, p);
            let term = (self.ys[j] * numerator).rem_euclid(p) * inv % p;
            self.work.set(j, NUMERATOR, numerator);
            self.work.set(j, DENOMINATOR, denominator);
            self.work.set(j, INVERSE, inv);
            self.work.set(j, TERM, term);
            total = (total + term) % p;
        }
        total
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Erased");
    t.legend("target", "Corrupted in transit");
    t.legend("done", "Recovered");
    t.legend("visited", "Spare symbol agrees");
    t.legend("path", "Spare symbol disagrees");
    let data = input["data"].as_i64_vec();
    let erased = input["erased"].as_i64_vec();
    let mut corrupted = Vec::new();
    for pair in input["corrupted"].as_array() {
        corrupted.push((pair[0].as_i64(), pair[1].as_i64()));
    }
    let p = input["prime"].as_i64();
    let n = input["n"].as_i64();
    let k = data.len() as i64;
    let mut code = ReedSolomon::new(p, k, n, t);
    t.set("modulus", p);
    t.note(format!(
        "The {k} data symbols are the polynomial's values at x = 0 to {}. Interpolate to get its values at x = {k} to {}",
        k - 1,
        n - 1
    ));
    code.encode(&data);
    code.transmit(&erased, &corrupted);
    if erased.len() as i64 <= n - k {
        t.note(format!("Draw the polynomial through the first {k} symbols that arrived, and read off the rest"));
    }
    let (status, decoded) = code.decode(&erased);
    if status == Status::Ok {
        if decoded != data {
            t.note(
                "Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice",
            );
        } else if erased.len() as i64 == n - k {
            t.note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed");
        } else {
            t.note("The data is recovered, and every spare symbol agrees with the polynomial");
        }
    }
}
