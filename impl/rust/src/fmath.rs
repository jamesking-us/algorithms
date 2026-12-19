//! Elementary functions that give the same bits in every language.
//!
//! The standard `exp`, `ln`, `sin`, `cos` and `tanh` (`f64::exp` and friends) are allowed to
//! differ in the last digit between languages and platforms, and a single different digit can
//! change which way a randomized algorithm goes. These versions use only `+`, `-`, `*` and `/`,
//! which IEEE 754 defines exactly, in the same order in every tracer library, so they always
//! agree. They are accurate to about 15 significant digits. Square root, floor, abs, min and
//! max are exact everywhere: use the standard ones. Never use `f64::mul_add`, `powi` or `powf`
//! where the other languages multiply.

// The constants are written out as in the other tracer libraries, digit for digit.
#![allow(clippy::approx_constant)]

pub const PI: f64 = 3.141592653589793;

const LN2_HI: f64 = 0.6931471803691238;
const LN2_LO: f64 = 1.9082149292705877e-10;
const INV_LN2: f64 = 1.4426950408889634;
const PIO2_HI: f64 = 1.5707963267341256;
const PIO2_LO: f64 = 6.077100506506192e-11;
const TWO_OVER_PI: f64 = 0.6366197723675814;
const SQRT2: f64 = 1.4142135623730951;
const SQRT_HALF: f64 = 0.7071067811865476;

/// Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return (k mod 4, r).
fn reduce(x: f64) -> (i64, f64) {
    let k = (x * TWO_OVER_PI + 0.5).floor();
    let r = (x - k * PIO2_HI) - k * PIO2_LO;
    let quarter = k as i64;
    (((quarter % 4) + 4) % 4, r)
}

fn sin_small(r: f64) -> f64 {
    let r2 = r * r;
    let mut p = 1.0;
    let mut n = 15;
    while n > 1 {
        p = 1.0 - r2 * p / ((n - 1) * n) as f64;
        n -= 2;
    }
    r * p
}

fn cos_small(r: f64) -> f64 {
    let r2 = r * r;
    let mut p = 1.0;
    let mut n = 16;
    while n > 0 {
        p = 1.0 - r2 * p / ((n - 1) * n) as f64;
        n -= 2;
    }
    p
}

pub fn exp(x: f64) -> f64 {
    let x = if x > 709.0 { 709.0 } else { x };
    if x < -745.0 {
        return 0.0;
    }
    let kf = (x * INV_LN2 + 0.5).floor();
    let r = (x - kf * LN2_HI) - kf * LN2_LO;
    let mut p = 1.0;
    for n in (1..=13).rev() {
        p = 1.0 + r * p / n as f64;
    }
    let mut k = kf as i64;
    while k > 0 {
        p *= 2.0;
        k -= 1;
    }
    while k < 0 {
        p *= 0.5;
        k += 1;
    }
    p
}

/// Natural logarithm. x must be positive.
pub fn log(x: f64) -> f64 {
    let mut x = x;
    let mut k: i64 = 0;
    while x >= SQRT2 {
        x *= 0.5;
        k += 1;
    }
    while x < SQRT_HALF {
        x *= 2.0;
        k -= 1;
    }
    let s = (x - 1.0) / (x + 1.0);
    let s2 = s * s;
    let mut p = 0.0;
    let mut n = 21;
    while n > 1 {
        p = (p + 1.0 / n as f64) * s2;
        n -= 2;
    }
    k as f64 * LN2_HI + (2.0 * s * (1.0 + p) + k as f64 * LN2_LO)
}

pub fn sin(x: f64) -> f64 {
    match reduce(x) {
        (0, r) => sin_small(r),
        (1, r) => cos_small(r),
        (2, r) => -sin_small(r),
        (_, r) => -cos_small(r),
    }
}

pub fn cos(x: f64) -> f64 {
    match reduce(x) {
        (0, r) => cos_small(r),
        (1, r) => -sin_small(r),
        (2, r) => -cos_small(r),
        (_, r) => sin_small(r),
    }
}

pub fn tanh(x: f64) -> f64 {
    if x > 20.0 {
        return 1.0;
    }
    if x < -20.0 {
        return -1.0;
    }
    if -1.0 < x && x < 1.0 {
        // Near zero, sinh / cosh from their series; the formula below would lose digits.
        let x2 = x * x;
        let mut s = 1.0;
        let mut c = 1.0;
        let mut n = 19;
        while n > 1 {
            s = 1.0 + x2 * s / ((n - 1) * n) as f64;
            c = 1.0 + x2 * c / ((n - 2) * (n - 1)) as f64;
            n -= 2;
        }
        return x * s / c;
    }
    let e = exp(2.0 * x);
    (e - 1.0) / (e + 1.0)
}

/// The logistic function 1 / (1 + e^-x).
pub fn sigmoid(x: f64) -> f64 {
    1.0 / (1.0 + exp(-x))
}
