// Elementary functions that give the same bits in every language.
//
// The standard exp, log, sin, cos and tanh are allowed to differ in the last digit between
// languages and platforms, and a single different digit can change which way a randomized
// algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines exactly, in
// the same order in all the tracer libraries, so they always agree. They are accurate to
// about 15 significant digits. JavaScript never fuses a multiply and an add, so the order
// written here is the order computed.
//
// Square root, floor, abs, min and max are exact everywhere: use Math for those.

export const PI = 3.141592653589793;

const LN2_HI = 0.6931471803691238;
const LN2_LO = 1.9082149292705877e-10;
const INV_LN2 = 1.4426950408889634;
const PIO2_HI = 1.5707963267341256;
const PIO2_LO = 6.077100506506192e-11;
const TWO_OVER_PI = 0.6366197723675814;
const SQRT2 = 1.4142135623730951;
const SQRT_HALF = 0.7071067811865476;

export function exp(x: number): number {
  if (x > 709.0) {
    x = 709.0;
  }
  if (x < -745.0) {
    return 0.0;
  }
  let k = Math.floor(x * INV_LN2 + 0.5);
  const r = x - k * LN2_HI - k * LN2_LO;
  let p = 1.0;
  for (let n = 13; n > 0; n--) {
    p = 1.0 + (r * p) / n;
  }
  for (; k > 0; k--) {
    p *= 2.0;
  }
  for (; k < 0; k++) {
    p *= 0.5;
  }
  return p;
}

/** Natural logarithm. `x` must be positive. */
export function log(x: number): number {
  let k = 0;
  while (x >= SQRT2) {
    x *= 0.5;
    k++;
  }
  while (x < SQRT_HALF) {
    x *= 2.0;
    k--;
  }
  const s = (x - 1.0) / (x + 1.0);
  const s2 = s * s;
  let p = 0.0;
  for (let n = 21; n > 1; n -= 2) {
    p = (p + 1.0 / n) * s2;
  }
  return k * LN2_HI + (2.0 * s * (1.0 + p) + k * LN2_LO);
}

/** Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return k mod 4 and r. */
function reduce(x: number): [number, number] {
  const k = Math.floor(x * TWO_OVER_PI + 0.5);
  const r = x - k * PIO2_HI - k * PIO2_LO;
  return [((k % 4) + 4) % 4, r];
}

function sinSmall(r: number): number {
  const r2 = r * r;
  let p = 1.0;
  for (let n = 15; n > 1; n -= 2) {
    p = 1.0 - (r2 * p) / ((n - 1) * n);
  }
  return r * p;
}

function cosSmall(r: number): number {
  const r2 = r * r;
  let p = 1.0;
  for (let n = 16; n > 0; n -= 2) {
    p = 1.0 - (r2 * p) / ((n - 1) * n);
  }
  return p;
}

export function sin(x: number): number {
  const [quadrant, r] = reduce(x);
  if (quadrant === 0) return sinSmall(r);
  if (quadrant === 1) return cosSmall(r);
  if (quadrant === 2) return -sinSmall(r);
  return -cosSmall(r);
}

export function cos(x: number): number {
  const [quadrant, r] = reduce(x);
  if (quadrant === 0) return cosSmall(r);
  if (quadrant === 1) return -sinSmall(r);
  if (quadrant === 2) return -cosSmall(r);
  return sinSmall(r);
}

export function tanh(x: number): number {
  if (x > 20.0) {
    return 1.0;
  }
  if (x < -20.0) {
    return -1.0;
  }
  if (-1.0 < x && x < 1.0) {
    // Near zero, sinh / cosh from their series; the formula below would lose digits.
    const x2 = x * x;
    let s = 1.0;
    let c = 1.0;
    for (let n = 19; n > 1; n -= 2) {
      s = 1.0 + (x2 * s) / ((n - 1) * n);
      c = 1.0 + (x2 * c) / ((n - 2) * (n - 1));
    }
    return (x * s) / c;
  }
  const e = exp(2.0 * x);
  return (e - 1.0) / (e + 1.0);
}

/** The logistic function 1 / (1 + e^-x). */
export function sigmoid(x: number): number {
  return 1.0 / (1.0 + exp(-x));
}
