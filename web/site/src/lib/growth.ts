// Growth laws for the complexity lab: which simple function of n best describes a row of measurements.

export interface Law {
  id: string;
  /** How the law is written after the constant, e.g. "n log₂ n". Empty for a constant. */
  text: string;
  f: (n: number) => number;
}

export const LAWS: Law[] = [
  { id: 'constant', text: '', f: () => 1 },
  { id: 'log', text: 'log₂ n', f: (n) => Math.log2(n) },
  { id: 'sqrt', text: '√n', f: (n) => Math.sqrt(n) },
  { id: 'linear', text: 'n', f: (n) => n },
  { id: 'linearithmic', text: 'n log₂ n', f: (n) => n * Math.log2(n) },
  { id: 'quadratic', text: 'n²', f: (n) => n * n },
  { id: 'cubic', text: 'n³', f: (n) => n * n * n },
];

export interface Fit {
  law: Law;
  /** The constant in front: counts ≈ scale · law.f(n). */
  scale: number;
  at: (n: number) => number;
}

/**
 * The law whose shape matches the measurements most closely. Each law is scaled to fit, and the one
 * left with the smallest spread of ratios (on a log scale) wins. Returns null when there is too
 * little to go on: fewer than three sizes with a count above zero.
 */
export function fit(sizes: number[], counts: number[]): Fit | null {
  const points = sizes.map((n, k) => [n, counts[k]] as const).filter(([n, y]) => n > 1 && y > 0);
  if (points.length < 3) return null;
  let best: { law: Law; scale: number; spread: number } | null = null;
  for (const law of LAWS) {
    const ratios = points.map(([n, y]) => Math.log(y / law.f(n)));
    const mean = ratios.reduce((a, b) => a + b, 0) / ratios.length;
    const spread = ratios.reduce((a, r) => a + (r - mean) ** 2, 0) / ratios.length;
    // On a tie the simpler law, listed first, is kept.
    if (!best || spread < best.spread - 1e-12) best = { law, scale: Math.exp(mean), spread };
  }
  const { law, scale } = best!;
  return { law, scale, at: (n) => scale * law.f(n) };
}

/** A constant with two significant figures, so "0.26 n²" rather than "0.2581 n²". */
export function constant(value: number): string {
  if (value >= 100) return String(Math.round(value));
  return String(Number(value.toPrecision(2)));
}

export function describeFit(found: Fit | null): string {
  if (!found) return 'too little to tell';
  const scale = constant(found.scale);
  return found.law.text ? `≈ ${scale} · ${found.law.text}` : `≈ ${scale}, whatever n is`;
}

/** Round axis values: 1, 2 or 5 times a power of ten, about `target` of them up to `max`. */
export function ticks(max: number, target = 5): number[] {
  if (!(max > 0)) return [0];
  const rough = max / target;
  const power = 10 ** Math.floor(Math.log10(rough));
  const step = [1, 2, 5, 10].map((m) => m * power).find((s) => s >= rough)!;
  const out: number[] = [];
  for (let v = 0; v <= max + step * 1e-9; v += step) out.push(Number(v.toPrecision(12)));
  return out;
}
