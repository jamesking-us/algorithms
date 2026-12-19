// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/** How many decimal digits x has. Zero has one. */
function digits(x: number): number {
  let count = 1;
  while (x >= 10) {
    x = Math.floor(x / 10);
    count += 1;
  }
  return count;
}

/** x with a bar before its last `half` digits: 1234 with half 2 is 12|34. */
function splitText(x: number, half: number): string {
  const low = String(x % 10 ** half);
  return String(Math.floor(x / 10 ** half)) + '|' + '0'.repeat(half - low.length) + low;
}

/** One multiplication, drawn as the tree of the calls it makes. Products can pass 2^53, so they are bigints. */
class Karatsuba {
  private readonly t: Tracer;
  private readonly calls: TracedNodes;
  private multiplications = 0; // how many products of two single digits have been needed

  constructor(t: Tracer) {
    this.t = t;
    this.calls = t.nodes('calls', 'tree');
  }

  /** Return x times y. Neither may be negative, and both must be below 10^8.
   *
   * The call hangs its node under `parent`, as child number `part`. */
  multiply(x: number, y: number, parent: TracedNode | null = null, part: string = ''): bigint {
    if (x === 0 || y === 0) {
      return 0n; // nothing to multiply, so nothing is drawn
    }
    this.t.enter('multiply', { x, y });
    const size = Math.max(digits(x), digits(y));
    if (size === 1) {
      const leaf = this.calls.create(1, `${x}×${y}`);
      if (parent !== null) {
        parent.setChild(part, leaf);
      }
      const single = BigInt(x * y); // the base case: one multiplication of two digits
      this.multiplications += 1;
      leaf.note(String(single));
      leaf.mark('done');
      this.t.set('multiplications', this.multiplications);
      this.t.exit();
      return single;
    }

    const node = this.calls.create(size);
    if (parent !== null) {
      parent.setChild(part, node);
    }
    const half = Math.floor(size / 2);
    const scale = 10 ** half;
    const a = Math.floor(x / scale); // x = a·scale + b
    const b = x % scale;
    const c = Math.floor(y / scale); // y = c·scale + d
    const d = y % scale;
    node.note(splitText(x, half) + ' × ' + splitText(y, half));
    node.mark('active');
    const high = this.multiply(a, c, node, '1');
    const low = this.multiply(b, d, node, '2');
    // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
    let cross = this.multiply(Math.abs(a - b), Math.abs(c - d), node, '3');
    if ((a < b) !== (c < d)) {
      cross = -cross; // the two differences have opposite signs
    }
    const middle = high + low - cross;
    const big = BigInt(scale);
    const product = high * big * big + middle * big + low;
    const sign = cross >= 0n ? '−' : '+';
    const magnitude = cross < 0n ? -cross : cross;
    this.t.note(`${x} × ${y} = ${high} × ${big * big} + (${high} + ${low} ${sign} ${magnitude}) × ${scale} + ${low}`);
    node.note(String(product));
    node.mark('done');
    this.t.exit();
    return product;
  }
}

export function run(input: { x: number; y: number }, t: Tracer): void {
  const x = input.x;
  const y = input.y;
  t.set('schoolbook multiplications', digits(x) * digits(y));
  const product = new Karatsuba(t).multiply(x, y);
  t.set('product', String(product));
}
