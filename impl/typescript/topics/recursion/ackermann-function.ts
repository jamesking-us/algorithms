// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
import type { TracedGrid, TracedPlot, Tracer } from '#algoviz';

/** Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is. */
class Ackermann {
  private readonly values: TracedGrid; // values[m][n] = A(m, n), written each time a call returns it
  private readonly depth: TracedPlot;
  private readonly t: Tracer;
  private calls = 0;

  constructor(values: TracedGrid, depth: TracedPlot, t: Tracer) {
    this.values = values;
    this.depth = depth;
    this.t = t;
  }

  a(m: number, n: number, level: number): number {
    this.t.enter('A', { m, n });
    this.calls += 1;
    this.t.set('calls', this.calls);
    this.depth.add('stack depth', this.calls, level);
    let result: number;
    if (m === 0) {
      result = n + 1;
    } else if (n === 0) {
      result = this.a(m - 1, 1, level + 1);
    } else {
      const inner = this.a(m, n - 1, level + 1); // the inner call must finish before the outer can start
      result = this.a(m - 1, inner, level + 1);
    }
    this.values.set(m, n, result);
    this.t.exit();
    return result;
  }
}

/** A(m, n), untraced, keeping in widest[0] the largest second argument of any call. It sizes the table. */
function widestN(m: number, n: number, widest: number[]): number {
  widest[0] = Math.max(widest[0], n);
  if (m === 0) {
    return n + 1;
  }
  if (n === 0) {
    return widestN(m - 1, 1, widest);
  }
  return widestN(m - 1, widestN(m, n - 1, widest), widest);
}

export function run(input: { m: number; n: number }, t: Tracer): void {
  const m = input.m;
  const n = input.n;
  const widest = [0];
  widestN(m, n, widest);
  const rows: string[] = [];
  const cols: string[] = [];
  for (let r = 0; r < m + 1; r++) {
    rows.push(`m=${r}`);
  }
  for (let c = 0; c < widest[0] + 1; c++) {
    cols.push(String(c));
  }
  const values = t.table('values', rows, cols);
  const depth = t.plot('depth', ['stack depth'], 'call', 'depth');
  const ackermann = new Ackermann(values, depth, t);
  const result = ackermann.a(m, n, 1);
  values.mark(m, n, 'done');
  t.set('A', result);
}
