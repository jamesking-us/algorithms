//! CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//!
//! Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
//! atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
//! factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
//! to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
//! gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//!
//! Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.

use algoviz::prelude::*;

const BITS: i64 = 16;
const ONE: i64 = 1 << BITS; // 1.0 in fixed point
/// atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
const ANGLES: [i64; 16] = [51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2];
const QUARTER_TURN: i64 = 102944; // π/2 in units of 2^−16
// the columns of the steps table
const ATAN: usize = 0;
const D: usize = 1;
const X: usize = 2;
const Y: usize = 3;
const LEFT: usize = 4;

/// The square root by Newton's iteration.
///
/// Written out, with a fixed number of steps, so that all four languages of this site compute
/// exactly the same digits. In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point.
fn gain(steps: usize) -> i64 {
    let mut k = 1.0;
    let mut scale = 1.0;
    for _ in 0..steps {
        k /= square_root(1.0 + scale * scale);
        scale /= 2.0;
    }
    (k * ONE as f64 + 0.5) as i64
}

/// A fixed-point number as a double.
fn real(value: i64) -> f64 {
    value as f64 / ONE as f64
}

/// A fixed-point angle in radians, in degrees.
fn degrees(angle: i64) -> f64 {
    real(angle) * 180.0 / fmath::PI
}

/// Where the steps are shown.
struct Views<'a> {
    table: &'a mut TracedGrid,
    plane: &'a mut TracedPlane,
    chart: &'a TracedPlot,
}

/// Return (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.
///
/// With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
/// length without the final multiplication.
fn cordic(angle: i64, steps: usize, prescale: bool, views: Views, t: &Tracer) -> (i64, i64) {
    let Views { table, plane, chart } = views;
    let k = gain(steps);
    t.set("K", real(k));
    let mut x = if prescale { k } else { ONE };
    let mut y = 0;
    let mut z = angle; // the angle still to turn
    // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
    if z > QUARTER_TURN {
        let old_x = x;
        x = -y;
        y = old_x;
        z -= QUARTER_TURN;
        t.note("More than 90° to go: turn a quarter first, which only swaps x and y");
    } else if z < -QUARTER_TURN {
        let old_x = x;
        x = y;
        y = -old_x;
        z += QUARTER_TURN;
        t.note("More than 90° the other way: turn a quarter first, which only swaps x and y");
    }
    let mut tip = plane.add_with(real(x), real(y), "start", "dot");
    plane.path("vector", &[(0.0, 0.0), (real(x), real(y))], false, "active");
    chart.add("angle left", 0, degrees(z));
    for i in 0..steps {
        let d: i64 = if z >= 0 { 1 } else { -1 }; // turn towards the target
        table.set_real(i, ATAN, degrees(ANGLES[i]));
        table.set(i, D, d);
        let next_x = x - d * (y >> i); // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
        let next_y = y + d * (x >> i);
        x = next_x;
        y = next_y;
        z -= d * ANGLES[i];
        table.set_real(i, X, real(x));
        table.set_real(i, Y, real(y));
        table.set_real(i, LEFT, degrees(z));
        chart.add("angle left", i + 1, degrees(z));
        plane.mark(tip, "visited");
        tip = plane.add_with(real(x), real(y), (i + 1).to_string().as_str(), "dot");
        plane.path("vector", &[(0.0, 0.0), (real(x), real(y))], false, "active");
    }
    if !prescale {
        t.set("length", square_root(real(x) * real(x) + real(y) * real(y)));
        x = (x * k) >> BITS; // undo the stretching of all the steps at once
        y = (y * k) >> BITS;
        t.note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle");
    } else {
        t.note("The vector started K long, so the stretch of the steps has brought it to the unit circle");
    }
    plane.mark(tip, "visited");
    tip = plane.add_with(real(x), real(y), "cos, sin", "diamond");
    plane.mark(tip, "path");
    plane.path("vector", &[(0.0, 0.0), (real(x), real(y))], false, "path");
    t.set("cos", real(x));
    t.set("sin", real(y));
    (x, y)
}

/// Points around the circle of radius 1, where the answer lies.
fn unit_circle(segments: i64) -> Vec<(f64, f64)> {
    let mut circle = Vec::new();
    for k in 0..segments {
        let angle = 2.0 * fmath::PI * k as f64 / segments as f64;
        circle.push((fmath::cos(angle), fmath::sin(angle)));
    }
    circle
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Vector");
    t.legend("path", "Result");
    let steps = input["steps"].as_usize();
    let radians = input["degrees"].as_f64() * fmath::PI / 180.0;
    let angle =
        if radians >= 0.0 { (radians * ONE as f64 + 0.5) as i64 } else { -((-radians * ONE as f64 + 0.5) as i64) };
    t.set("angle", input["degrees"].as_f64());
    let mut plane = t.plane("rotation", &input["plane"]);
    plane.path("unit circle", &unit_circle(48), true, None);
    plane.path("target", &[(0.0, 0.0), (1.2 * fmath::cos(radians), 1.2 * fmath::sin(radians))], false, None);
    let mut rows = Vec::new();
    for i in 0..steps {
        rows.push(i.to_string());
    }
    let mut table = t.table("steps", &rows, &["atan 2^-i (°)", "d", "x", "y", "angle left (°)"]);
    let chart = t.plot("angle", &["angle left"], "step", "degrees");
    let prescale = input.contains("prescale") && input["prescale"].as_bool();
    cordic(angle, steps, prescale, Views { table: &mut table, plane: &mut plane, chart: &chart }, t);
}
