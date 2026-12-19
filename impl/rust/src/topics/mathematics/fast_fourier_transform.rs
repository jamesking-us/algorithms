//! Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
//! multiplying value by value, and turning the products back into coefficients.

use algoviz::prelude::*;

/// Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane.
struct Values {
    name: String,
    re: Vec<f64>,
    im: Vec<f64>,
    plane: TracedPlane,
}

impl Values {
    fn new(name: &str, extent: i64, t: &Tracer) -> Values {
        let spec = Json::object(vec![
            ("x_min", Json::from(-extent)),
            ("x_max", Json::from(extent)),
            ("y_min", Json::from(-extent)),
            ("y_max", Json::from(extent)),
            ("x_label", Json::from("real")),
            ("y_label", Json::from("imaginary")),
        ]);
        Values { name: name.to_string(), re: Vec::new(), im: Vec::new(), plane: t.plane(name, &spec) }
    }

    fn add(&mut self, x: f64, y: f64) {
        self.re.push(x);
        self.im.push(y);
        let label = format!("{}{}", self.name, self.re.len() - 1);
        self.plane.add_with(x, y, label.as_str(), "dot");
    }

    fn size(&self) -> usize {
        self.re.len()
    }

    fn set(&mut self, k: usize, x: f64, y: f64) {
        self.re[k] = x;
        self.im[k] = y;
        self.plane.move_to(k, x, y);
    }

    fn swap(&mut self, i: usize, j: usize) {
        let x = self.re[i];
        let y = self.im[i];
        self.set(i, self.re[j], self.im[j]);
        self.set(j, x, y);
    }
}

/// No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes.
fn size_bound(coefficients: &[i64]) -> i64 {
    coefficients.iter().map(|c| c.abs()).sum()
}

/// Half the width of a plane that holds values up to the bound, with a margin.
fn extent(bound: i64) -> i64 {
    bound + bound / 4 + 1
}

/// A polynomial's coefficients, lowest power first, padded with zeros to n.
fn coefficients(name: &str, given: &[i64], n: usize, t: &Tracer) -> Values {
    let mut values = Values::new(name, extent(size_bound(given)), t);
    for k in 0..n {
        values.add(if k < given.len() { given[k] as f64 } else { 0.0 }, 0.0);
    }
    values
}

/// Move every element to the index whose binary digits are those of its own index, reversed.
fn reorder(values: &mut Values) {
    let n = values.size();
    let mut j = 0; // i with its bits reversed: counts upwards from the high bit instead of the low one
    for i in 1..n {
        let mut bit = n / 2;
        while j >= bit {
            // this bit of j is 1: clear it and carry into the next lower bit
            j -= bit;
            bit /= 2;
        }
        j += bit;
        if i < j {
            values.swap(i, j);
        }
    }
}

/// The butterfly network: a column of n nodes before the first stage and after each one, and its wires.
fn network_drawing(n: usize) -> Json {
    let mut stages = 0;
    while (1 << stages) < n {
        stages += 1;
    }
    let mut nodes = Vec::new();
    for stage in 0..=stages {
        for row in 0..n {
            let x = if stages == 0 { 0.5 } else { 0.08 + 0.84 * stage as f64 / stages as f64 };
            let y = if n == 1 { 0.5 } else { 0.1 + 0.8 * row as f64 / (n - 1) as f64 };
            nodes.push(Json::object(vec![
                ("label", Json::from(row.to_string())),
                ("x", Json::from(x)),
                ("y", Json::from(y)),
            ]));
        }
    }
    let mut edges = Vec::new();
    let mut half = 1;
    for stage in 0..stages {
        for row in 0..n {
            let partner = row ^ half; // the other end of its butterfly
            edges.push(Json::from(vec![stage * n + row, (stage + 1) * n + row]));
            edges.push(Json::from(vec![stage * n + partner, (stage + 1) * n + row]));
        }
        half *= 2;
    }
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::from(nodes)), ("edges", Json::from(edges))])
}

/// Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
///
/// Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
/// other way and every butterfly halves its results: that turns values back into coefficients.
fn transform(values: &mut Values, invert: bool, t: &Tracer, network: Option<&TracedGraph>) {
    let n = values.size();
    reorder(values);
    let mut stage = 0;
    let mut size = 2;
    while size <= n {
        let half = size / 2;
        for k in 0..half {
            // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
            let mut angle = 2.0 * fmath::PI * k as f64 / size as f64;
            if invert {
                angle = -angle;
            }
            let wr = fmath::cos(angle);
            let wi = fmath::sin(angle);
            t.set("w", format!("e^({}2πi·{k}/{size})", if invert { "-" } else { "" }));
            for start in (0..n).step_by(size) {
                let i = start + k;
                let j = i + half;
                values.plane.pair(i, j);
                // i holds the value of the even-indexed half, j that of the odd-indexed half.
                let ur = values.re[i];
                let ui = values.im[i];
                let vr = values.re[j] * wr - values.im[j] * wi; // w times the value at j
                let vi = values.re[j] * wi + values.im[j] * wr;
                if invert {
                    values.set(i, (ur + vr) * 0.5, (ui + vi) * 0.5);
                    values.set(j, (ur - vr) * 0.5, (ui - vi) * 0.5);
                } else {
                    values.set(i, ur + vr, ui + vi);
                    values.set(j, ur - vr, ui - vi);
                }
                if let Some(network) = network {
                    for row in [i, j] {
                        network.mark_edge(stage * n + i, (stage + 1) * n + row, "tree");
                        network.mark_edge(stage * n + j, (stage + 1) * n + row, "tree");
                    }
                }
            }
        }
        stage += 1;
        size *= 2;
    }
    t.set("w", Json::Null);
}

/// Return the coefficients of the product of two polynomials, each given lowest power first.
fn multiply(first: &[i64], second: &[i64], t: &Tracer) -> TracedArray {
    let length = first.len() + second.len() - 1;
    let mut n = 1;
    while n < length {
        n *= 2;
    }
    let mut a = coefficients("a", first, n, t);
    let mut b = coefficients("b", second, n, t);
    t.note(format!("The product has {length} coefficients, so both are padded with zeros to {n}, a power of two"));

    t.note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage");
    transform(&mut a, false, t, None);
    t.note("Transform b in the same way");
    transform(&mut b, false, t, None);

    t.note("Multiply value by value: these are the values of the product at the same points");
    let mut c = Values::new("c", extent(size_bound(first) * size_bound(second)), t); // no value of the product is larger
    for k in 0..n {
        c.add(a.re[k] * b.re[k] - a.im[k] * b.im[k], a.re[k] * b.im[k] + a.im[k] * b.re[k]);
    }

    t.note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end");
    transform(&mut c, true, t, None);
    t.note("Every value now lies on the real axis, up to rounding error: round each to a whole number");
    let mut product = t.array("product", vec![0; length]);
    for k in 0..length {
        product.set(k, (c.re[k] + 0.5).floor() as i64);
    }
    product
}

/// The decimal digits of x, the units first.
fn digits(mut x: i64) -> Vec<i64> {
    let mut result = vec![x % 10];
    x /= 10;
    while x > 0 {
        result.push(x % 10);
        x /= 10;
    }
    result
}

/// Return x times y, multiplying their digits as the coefficients of two polynomials in 10.
fn multiply_numbers(x: i64, y: i64, t: &Tracer) -> i64 {
    // One more digit, a zero, so that the last carry has a place to go.
    let mut first = digits(x);
    first.push(0);
    let mut product = multiply(&first, &digits(y), t);
    t.note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits");
    let mut carry = 0;
    for i in 0..product.size() {
        let total = product.get(i) + carry;
        product.set(i, total % 10);
        carry = total / 10;
        t.set("carry", carry);
    }
    let mut result = 0;
    for i in (0..product.size()).rev() {
        result = result * 10 + product.peek(i);
    }
    t.set("product", result);
    result
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("x") {
        let x = input["x"].as_i64();
        let y = input["y"].as_i64();
        multiply_numbers(x, y, t);
    } else if input.contains("values") {
        let given = input["values"].as_i64_vec();
        let n = given.len();
        let mut values = coefficients("a", &given, n, t);
        let network = t.graph("network", &network_drawing(n));
        t.note(
            "Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly",
        );
        transform(&mut values, false, t, Some(&network));
        t.note(format!("Entry k now holds the value of the polynomial at the k-th of the {n} roots of 1"));
    } else {
        multiply(&input["a"].as_i64_vec(), &input["b"].as_i64_vec(), t);
    }
}
