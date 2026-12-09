// State for pegs holding discs of different sizes (the Tower of Hanoi).

import type { TraceEvent } from './trace';

export interface PegsState {
  kind: 'pegs';
  id: string;
  names: string[];
  /** The discs on each peg, bottom first. A disc is its size, 1 for the smallest. */
  pegs: number[][];
  discs: number;
}

export function emptyPegs(e: TraceEvent): PegsState {
  const names: string[] = e.pegs;
  const discs: number = e.discs;
  const first = Array.from({ length: discs }, (_, k) => discs - k);
  return { kind: 'pegs', id: e.id, names, pegs: names.map((_, k) => (k === 0 ? first : [])), discs };
}

/** Apply one `pegs.*` event (other than `pegs.new`) in place. Returns a counter to bump, if any. */
export function applyPegs(s: PegsState, e: TraceEvent): string | null {
  if (e.op !== 'pegs.move') return null;
  const from = s.pegs[e.from];
  const disc = from[from.length - 1];
  if (disc === undefined) return null;
  // Arrays are replaced, not changed in place, so earlier snapshots keep their own.
  s.pegs = s.pegs.map((peg, k) => (k === e.from ? peg.slice(0, -1) : k === e.to ? [...peg, disc] : peg));
  return 'moves';
}
