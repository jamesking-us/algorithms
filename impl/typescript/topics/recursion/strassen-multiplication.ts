// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

type Matrix = number[][];

// The seven products, written with the quarters of the two matrices a call is given.
const PRODUCTS = [
  '(A11 + A22) × (B11 + B22)',
  '(A21 + A22) × B11',
  'A11 × (B12 − B22)',
  'A22 × (B21 − B11)',
  '(A11 + A12) × B22',
  '(A21 − A11) × (B11 + B12)',
  '(A12 − A22) × (B21 + B22)',
];
// The quarters of the result, in reading order: C11, C12, C21, C22.
const QUARTERS = ['M1 + M4 − M5 + M7', 'M3 + M5', 'M2 + M4', 'M1 − M2 + M3 + M6'];

function add(x: Matrix, y: Matrix): Matrix {
  return x.map((rowX, i) => rowX.map((p, j) => p + y[i][j]));
}

function subtract(x: Matrix, y: Matrix): Matrix {
  return x.map((rowX, i) => rowX.map((p, j) => p - y[i][j]));
}

/** The quarter of x whose first cell is (top, left). */
function quarter(x: Matrix, top: number, left: number): Matrix {
  const half = Math.floor(x.length / 2);
  return x.slice(top, top + half).map((row) => row.slice(left, left + half));
}

/** Put four quarters back together. */
function join(c11: Matrix, c12: Matrix, c21: Matrix, c22: Matrix): Matrix {
  return [...c11.map((left, i) => [...left, ...c12[i]]), ...c21.map((left, i) => [...left, ...c22[i]])];
}

/** One multiplication, drawn as the tree of the calls it makes. */
class Strassen {
  private readonly t: Tracer;
  readonly calls: TracedNodes;
  private multiplications = 0; // how many products of two numbers have been needed
  private explained = false; // whether the note about undrawn products has been given

  constructor(t: Tracer) {
    this.t = t;
    this.calls = t.nodes('calls', 'tree');
  }

  /**
   * Return a times b. Both are n by n, and n is a power of two.
   *
   * `node` is this call's node in the tree, or null if the call is not drawn.
   */
  multiply(a: Matrix, b: Matrix, node: TracedNode | null): Matrix {
    const n = a.length;
    if (n === 1) {
      this.multiplications += 1;
      return [[a[0][0] * b[0][0]]]; // the base case: one multiplication of two numbers
    }
    const half = Math.floor(n / 2);
    const a11 = quarter(a, 0, 0);
    const a12 = quarter(a, 0, half);
    const a21 = quarter(a, half, 0);
    const a22 = quarter(a, half, half);
    const b11 = quarter(b, 0, 0);
    const b12 = quarter(b, 0, half);
    const b21 = quarter(b, half, 0);
    const b22 = quarter(b, half, half);
    const m1 = this.product(1, add(a11, a22), add(b11, b22), node);
    const m2 = this.product(2, add(a21, a22), b11, node);
    const m3 = this.product(3, a11, subtract(b12, b22), node);
    const m4 = this.product(4, a22, subtract(b21, b11), node);
    const m5 = this.product(5, add(a11, a12), b22, node);
    const m6 = this.product(6, subtract(a21, a11), add(b11, b12), node);
    const m7 = this.product(7, subtract(a12, a22), add(b21, b22), node);
    const c11 = add(subtract(add(m1, m4), m5), m7);
    const c12 = add(m3, m5);
    const c21 = add(m2, m4);
    const c22 = add(add(subtract(m1, m2), m3), m6);
    return join(c11, c12, c21, c22);
  }

  /**
   * Return x times y, which is product M`number` of the call drawn at `parent`.
   *
   * The first product of a drawn call is drawn in full. Each of the other six is a single
   * node: it is computed in the same way, without drawing the calls below it.
   */
  product(number: number, x: Matrix, y: Matrix, parent: TracedNode | null): Matrix {
    if (parent === null) {
      return this.multiply(x, y, null);
    }
    this.t.set(`M${number}`, PRODUCTS[number - 1]);
    const node = this.calls.create(x.length, `M${number}`);
    parent.setChild(String(number), node);
    return this.call(node, x, y, number === 1);
  }

  /** Run the call drawn at `node` and return x times y. Its own seven products are drawn only if `inFull`. */
  call(node: TracedNode, x: Matrix, y: Matrix, inFull: boolean): Matrix {
    const n = x.length;
    if (n === 1) {
      this.t.enter('multiply', { a: x[0][0], b: y[0][0] });
    } else {
      this.t.enter('multiply', { n });
      if (!inFull && !this.explained) {
        this.explained = true;
        this.t.note(
          'From here on a product of two matrices is a single node. It makes seven products ' +
            'of its own in the same way, and only the count of multiplications shows them',
        );
      }
    }
    node.mark('active');
    const result = this.multiply(x, y, inFull ? node : null);
    if (n === 1) {
      node.note(String(result[0][0]));
    }
    node.mark('done');
    if (n === 1 || !inFull) {
      this.t.set('multiplications', this.multiplications); // otherwise the calls below have shown it already
    }
    this.t.exit();
    return result;
  }
}

interface Table {
  values: number[][];
  row_labels?: string[] | null;
  col_labels?: string[] | null;
}

/**
 * Return the product of two n by n matrices of integers, where n is a power of two.
 *
 * `a` and `b` are tables in the standard input shape: `values` and the labels of the rows and columns.
 */
export function strassen(a: Table, b: Table, t: Tracer): Matrix {
  const n = a.values.length;
  const labels: string[] = [];
  for (let k = 0; k < n; k++) {
    labels.push(String(k + 1));
  }
  t.grid('A', a);
  t.grid('B', b);
  const c = t.table('C', labels, labels);
  t.set('schoolbook multiplications', n * n * n);

  const work = new Strassen(t);
  const root = work.calls.create(n, 'A×B');
  const product = work.call(root, a.values, b.values, true);

  if (n === 1) {
    c.set(0, 0, product[0][0]);
    return product;
  }
  const half = Math.floor(n / 2);
  for (const [k, formula] of QUARTERS.entries()) {
    const top = half * Math.floor(k / 2);
    const left = half * (k % 2);
    t.set(`C${Math.floor(k / 2) + 1}${(k % 2) + 1}`, formula);
    for (let r = top; r < top + half; r++) {
      for (let col = left; col < left + half; col++) {
        c.set(r, col, product[r][col]);
      }
    }
  }
  return product;
}

export function run(input: { a: Table; b: Table }, t: Tracer): void {
  strassen(input.a, input.b, t);
}
