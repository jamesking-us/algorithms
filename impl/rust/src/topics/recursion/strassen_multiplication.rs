//! Strassen multiplication: multiply two matrices with seven half-size products instead of eight.

use algoviz::prelude::*;

type Matrix = Vec<Vec<i64>>;

/// The seven products, written with the quarters of the two matrices a call is given.
const PRODUCTS: [&str; 7] = [
    "(A11 + A22) × (B11 + B22)",
    "(A21 + A22) × B11",
    "A11 × (B12 − B22)",
    "A22 × (B21 − B11)",
    "(A11 + A12) × B22",
    "(A21 − A11) × (B11 + B12)",
    "(A12 − A22) × (B21 + B22)",
];
/// The quarters of the result, in reading order: C11, C12, C21, C22.
const QUARTERS: [&str; 4] = ["M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"];

fn add(x: &Matrix, y: &Matrix) -> Matrix {
    let mut sum = x.clone();
    for r in 0..x.len() {
        for c in 0..x.len() {
            sum[r][c] += y[r][c];
        }
    }
    sum
}

fn subtract(x: &Matrix, y: &Matrix) -> Matrix {
    let mut difference = x.clone();
    for r in 0..x.len() {
        for c in 0..x.len() {
            difference[r][c] -= y[r][c];
        }
    }
    difference
}

/// The quarter of x whose first cell is (top, left).
fn quarter(x: &Matrix, top: usize, left: usize) -> Matrix {
    let half = x.len() / 2;
    let mut part = vec![vec![0; half]; half];
    for r in 0..half {
        for c in 0..half {
            part[r][c] = x[top + r][left + c];
        }
    }
    part
}

/// Put four quarters back together.
fn join(c11: &Matrix, c12: &Matrix, c21: &Matrix, c22: &Matrix) -> Matrix {
    let half = c11.len();
    let mut whole = vec![vec![0; 2 * half]; 2 * half];
    for r in 0..half {
        for c in 0..half {
            whole[r][c] = c11[r][c];
            whole[r][half + c] = c12[r][c];
            whole[half + r][c] = c21[r][c];
            whole[half + r][half + c] = c22[r][c];
        }
    }
    whole
}

/// One multiplication, drawn as the tree of the calls it makes.
struct Strassen<'a> {
    t: &'a Tracer,
    calls: TracedNodes,
    multiplications: i64, // how many products of two numbers have been needed
    explained: bool,      // whether the note about undrawn products has been given
}

impl<'a> Strassen<'a> {
    fn new(t: &'a Tracer) -> Strassen<'a> {
        Strassen { t, calls: t.nodes("calls", "tree"), multiplications: 0, explained: false }
    }

    /// Return a times b. Both are n by n, and n is a power of two.
    ///
    /// `node` is this call's node in the tree, or None if the call is not drawn.
    fn multiply(&mut self, a: &Matrix, b: &Matrix, node: Option<Node>) -> Matrix {
        let n = a.len();
        if n == 1 {
            self.multiplications += 1;
            return vec![vec![a[0][0] * b[0][0]]]; // the base case: one multiplication of two numbers
        }
        let half = n / 2;
        let (a11, a12, a21, a22) = (quarter(a, 0, 0), quarter(a, 0, half), quarter(a, half, 0), quarter(a, half, half));
        let (b11, b12, b21, b22) = (quarter(b, 0, 0), quarter(b, 0, half), quarter(b, half, 0), quarter(b, half, half));
        let m1 = self.product(1, &add(&a11, &a22), &add(&b11, &b22), node);
        let m2 = self.product(2, &add(&a21, &a22), &b11, node);
        let m3 = self.product(3, &a11, &subtract(&b12, &b22), node);
        let m4 = self.product(4, &a22, &subtract(&b21, &b11), node);
        let m5 = self.product(5, &add(&a11, &a12), &b22, node);
        let m6 = self.product(6, &subtract(&a21, &a11), &add(&b11, &b12), node);
        let m7 = self.product(7, &subtract(&a12, &a22), &add(&b21, &b22), node);
        let c11 = add(&subtract(&add(&m1, &m4), &m5), &m7);
        let c12 = add(&m3, &m5);
        let c21 = add(&m2, &m4);
        let c22 = add(&add(&subtract(&m1, &m2), &m3), &m6);
        join(&c11, &c12, &c21, &c22)
    }

    /// Run the call drawn at `node` and return x times y. Its own seven products are drawn only if `in_full`.
    fn call(&mut self, node: Node, x: &Matrix, y: &Matrix, in_full: bool) -> Matrix {
        let n = x.len();
        if n == 1 {
            self.t.enter("multiply", &[("a", x[0][0].into()), ("b", y[0][0].into())]);
        } else {
            self.t.enter("multiply", &[("n", n.into())]);
            if !in_full && !self.explained {
                self.explained = true;
                self.t.note(
                    "From here on a product of two matrices is a single node. It makes seven products \
                     of its own in the same way, and only the count of multiplications shows them",
                );
            }
        }
        self.calls.mark(node, "active");
        let result = self.multiply(x, y, if in_full { Some(node) } else { None });
        if n == 1 {
            self.calls.note(node, result[0][0].to_string());
        }
        self.calls.mark(node, "done");
        if n == 1 || !in_full {
            self.t.set("multiplications", self.multiplications); // otherwise the calls below have shown it already
        }
        self.t.exit();
        result
    }

    /// Return x times y, which is product M`number` of the call drawn at `parent`.
    ///
    /// The first product of a drawn call is drawn in full. Each of the other six is a single
    /// node: it is computed in the same way, without drawing the calls below it.
    fn product(&mut self, number: usize, x: &Matrix, y: &Matrix, parent: Option<Node>) -> Matrix {
        let Some(parent) = parent else {
            return self.multiply(x, y, None);
        };
        self.t.set(format!("M{number}"), PRODUCTS[number - 1]);
        let node = self.calls.create_labelled(x.len(), &format!("M{number}"));
        self.calls.set_child(parent, &number.to_string(), node);
        self.call(node, x, y, number == 1)
    }
}

/// The numbers of a table in the standard input shape.
fn values_of(table: &Json) -> Matrix {
    table["values"].as_array().iter().map(|row| row.as_i64_vec()).collect()
}

/// Return the product of two n by n matrices of integers, where n is a power of two.
///
/// `a` and `b` are tables in the standard input shape: `values` and the labels of the rows and columns.
fn strassen(a: &Json, b: &Json, t: &Tracer) -> Matrix {
    let (a_values, b_values) = (values_of(a), values_of(b));
    let n = a_values.len();
    let labels: Vec<String> = (0..n).map(|k| (k + 1).to_string()).collect();
    t.grid("A", a);
    t.grid("B", b);
    let mut c = t.table("C", &labels, &labels);
    t.set("schoolbook multiplications", n * n * n);

    let mut work = Strassen::new(t);
    let root = work.calls.create_labelled(n, "A×B");
    let product = work.call(root, &a_values, &b_values, true);

    if n == 1 {
        c.set(0, 0, product[0][0]);
        return product;
    }
    let half = n / 2;
    for k in 0..4 {
        let (top, left) = (half * (k / 2), half * (k % 2));
        t.set(format!("C{}{}", k / 2 + 1, k % 2 + 1), QUARTERS[k]);
        for r in top..top + half {
            for col in left..left + half {
                c.set(r, col, product[r][col]);
            }
        }
    }
    product
}

pub fn run(input: &Json, t: &Tracer) {
    strassen(&input["a"], &input["b"], t);
}
