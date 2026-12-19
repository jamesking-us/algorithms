// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
// multiplying value by value, and turning the products back into coefficients.
import { fmath, type GraphSpec, type TracedArray, type TracedGraph, type TracedPlane, type Tracer } from '#algoviz';

/** Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane. */
class Values {
  private readonly name: string;
  readonly re: number[] = [];
  readonly im: number[] = [];
  readonly plane: TracedPlane;

  constructor(name: string, extent: number, t: Tracer) {
    this.name = name;
    const spec = {
      x_min: -extent, x_max: extent, y_min: -extent, y_max: extent,
      x_label: 'real', y_label: 'imaginary',
    };
    this.plane = t.plane(name, spec);
  }

  add(x: number, y: number): void {
    this.re.push(x);
    this.im.push(y);
    this.plane.add(x, y, this.name + String(this.re.length - 1));
  }

  size(): number {
    return this.re.length;
  }

  set(k: number, x: number, y: number): void {
    this.re[k] = x;
    this.im[k] = y;
    this.plane.move(k, x, y);
  }

  swap(i: number, j: number): void {
    const x = this.re[i];
    const y = this.im[i];
    this.set(i, this.re[j], this.im[j]);
    this.set(j, x, y);
  }
}

/** No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes. */
function sizeBound(coefficients: number[]): number {
  return coefficients.reduce((sum, c) => sum + Math.abs(c), 0);
}

/** Half the width of a plane that holds values up to the bound, with a margin. */
function extent(bound: number): number {
  return bound + Math.floor(bound / 4) + 1;
}

/** A polynomial's coefficients, lowest power first, padded with zeros to n. */
function coefficients(name: string, given: number[], n: number, t: Tracer): Values {
  const values = new Values(name, extent(sizeBound(given)), t);
  for (let k = 0; k < n; k++) {
    values.add(k < given.length ? given[k] : 0.0, 0.0);
  }
  return values;
}

/** Move every element to the index whose binary digits are those of its own index, reversed. */
function reorder(values: Values): void {
  const n = values.size();
  let j = 0; // i with its bits reversed: counts upwards from the high bit instead of the low one
  for (let i = 1; i < n; i++) {
    let bit = Math.floor(n / 2);
    while (j >= bit) { // this bit of j is 1: clear it and carry into the next lower bit
      j -= bit;
      bit = Math.floor(bit / 2);
    }
    j += bit;
    if (i < j) {
      values.swap(i, j);
    }
  }
}

/** The butterfly network: a column of n nodes before the first stage and after each one, and its wires. */
function networkDrawing(n: number): GraphSpec {
  let stages = 0;
  while ((1 << stages) < n) {
    stages += 1;
  }
  const nodes: GraphSpec['nodes'] = [];
  for (let stage = 0; stage <= stages; stage++) {
    for (let row = 0; row < n; row++) {
      const x = stages === 0 ? 0.5 : 0.08 + 0.84 * stage / stages;
      const y = n === 1 ? 0.5 : 0.1 + 0.8 * row / (n - 1);
      nodes.push({ label: String(row), x, y });
    }
  }
  const edges: number[][] = [];
  let half = 1;
  for (let stage = 0; stage < stages; stage++) {
    for (let row = 0; row < n; row++) {
      const partner = row ^ half; // the other end of its butterfly
      edges.push([stage * n + row, (stage + 1) * n + row]);
      edges.push([stage * n + partner, (stage + 1) * n + row]);
    }
    half *= 2;
  }
  return { directed: true, nodes, edges };
}

/**
 * Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
 *
 * Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
 * other way and every butterfly halves its results: that turns values back into coefficients.
 */
function transform(values: Values, invert: boolean, t: Tracer, network: TracedGraph | null = null): void {
  const n = values.size();
  reorder(values);
  let size = 2;
  let stage = 0;
  while (size <= n) {
    const half = Math.floor(size / 2);
    for (let k = 0; k < half; k++) {
      // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
      let angle = 2.0 * fmath.PI * k / size;
      if (invert) {
        angle = -angle;
      }
      const wr = fmath.cos(angle);
      const wi = fmath.sin(angle);
      t.set('w', `e^(${invert ? '-' : ''}2πi·${k}/${size})`);
      for (let start = 0; start < n; start += size) {
        const i = start + k;
        const j = i + half;
        values.plane.pair(i, j);
        // i holds the value of the even-indexed half, j that of the odd-indexed half.
        const ur = values.re[i];
        const ui = values.im[i];
        const vr = values.re[j] * wr - values.im[j] * wi; // w times the value at j
        const vi = values.re[j] * wi + values.im[j] * wr;
        if (invert) {
          values.set(i, (ur + vr) * 0.5, (ui + vi) * 0.5);
          values.set(j, (ur - vr) * 0.5, (ui - vi) * 0.5);
        } else {
          values.set(i, ur + vr, ui + vi);
          values.set(j, ur - vr, ui - vi);
        }
        if (network !== null) {
          for (const row of [i, j]) {
            network.markEdge(stage * n + i, (stage + 1) * n + row, 'tree');
            network.markEdge(stage * n + j, (stage + 1) * n + row, 'tree');
          }
        }
      }
    }
    size *= 2;
    stage += 1;
  }
  t.set('w', null);
}

/** Return the coefficients of the product of two polynomials, each given lowest power first. */
function multiply(first: number[], second: number[], t: Tracer): TracedArray {
  const length = first.length + second.length - 1;
  let n = 1;
  while (n < length) {
    n *= 2;
  }
  const a = coefficients('a', first, n, t);
  const b = coefficients('b', second, n, t);
  t.note(`The product has ${length} coefficients, so both are padded with zeros to ${n}, a power of two`);

  t.note('Transform a: reorder by reversed binary index, then combine pairs, stage by stage');
  transform(a, false, t);
  t.note('Transform b in the same way');
  transform(b, false, t);

  t.note('Multiply value by value: these are the values of the product at the same points');
  const c = new Values('c', extent(sizeBound(first) * sizeBound(second)), t); // no value of the product is larger
  for (let k = 0; k < n; k++) {
    c.add(a.re[k] * b.re[k] - a.im[k] * b.im[k], a.re[k] * b.im[k] + a.im[k] * b.re[k]);
  }

  t.note('Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end');
  transform(c, true, t);
  t.note('Every value now lies on the real axis, up to rounding error: round each to a whole number');
  const product = t.array('product', new Array<number>(length).fill(0));
  for (let k = 0; k < length; k++) {
    product.set(k, Math.floor(c.re[k] + 0.5));
  }
  return product;
}

/** The decimal digits of x, the units first. */
function digits(x: number): number[] {
  const result = [x % 10];
  x = Math.floor(x / 10);
  while (x > 0) {
    result.push(x % 10);
    x = Math.floor(x / 10);
  }
  return result;
}

/** Return x times y, multiplying their digits as the coefficients of two polynomials in 10. */
function multiplyNumbers(x: number, y: number, t: Tracer): bigint {
  // One more digit, a zero, so that the last carry has a place to go.
  const product = multiply([...digits(x), 0], digits(y), t);
  t.note('Each coefficient is a sum of digit products. Carry the tens upwards to get the digits');
  let carry = 0;
  for (let i = 0; i < product.size(); i++) {
    const total = product.get(i) + carry;
    product.set(i, total % 10);
    carry = Math.floor(total / 10);
    t.set('carry', carry);
  }
  // The product of two numbers of eight digits can need more digits than a double holds.
  let result = 0n;
  for (let i = product.size() - 1; i >= 0; i--) {
    result = result * 10n + BigInt(product.peek(i));
  }
  t.set('product', result);
  return result;
}

interface Input {
  x?: number;
  y?: number;
  values?: number[];
  a?: number[];
  b?: number[];
}

export function run(input: Input, t: Tracer): void {
  if (input.x !== undefined) {
    multiplyNumbers(input.x, input.y!, t);
  } else if (input.values !== undefined) {
    const given = input.values;
    const n = given.length;
    const values = coefficients('a', given, n, t);
    const network = t.graph('network', networkDrawing(n));
    t.note('Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly');
    transform(values, false, t, network);
    t.note(`Entry k now holds the value of the polynomial at the k-th of the ${n} roots of 1`);
  } else {
    multiply(input.a!, input.b!, t);
  }
}
