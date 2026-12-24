// Keeping the text on the stage clear of other text. Pure functions, so they can be tested.
//
// Each view places its own labels, by its own geometry, in world units. On a small stage text stops
// shrinking at its least size, so labels that were clear of one another on a large drawing meet,
// and labels of two different views can meet at any size. This is the last word, in pixels: labels
// that belong beside a thing rather than in it (a weight, a note, a point's name) move by the
// least that makes them clear of everything that cannot move and of the labels already placed.

export interface Piece {
  /** Where the label would be if it were not moved: its top left corner, in pixels. */
  x: number;
  y: number;
  w: number;
  h: number;
  /** How the label may move, or null for one that must stay. */
  way: Way | null;
  /** The move it has now, which it keeps while that is still clear: labels should not flicker. */
  held?: Shift;
  /** A little more than the label itself (a node's disc around its name) that a moved label should not lie on. */
  halo?: number;
}

export interface Way {
  /** The lower, the sooner it is placed, and so the nearer to home it stays. */
  order: number;
  /** The furthest it may go, in multiples of its own height. */
  reach: number;
  /** Some labels point at what they name, or name a line, and may only go up or down, or only down. */
  only?: 'vertical' | 'down';
  /** Whether it may also be pushed in from the edge of the stage, and off whatever is there, though it moves only up or down otherwise. */
  inward?: boolean;
  /** Whether it is better not shown than written over other text. */
  drops?: boolean;
  /** The share of its area that may lie on other text before it is dropped, if not LOST. */
  slack?: number;
}

export interface Shift {
  dx: number;
  dy: number;
  hidden: boolean;
}

const HOME: Shift = { dx: 0, dy: 0, hidden: false };
/** Pixels left between two labels when one is moved off the other. */
const GAP = 1.5;
/** The least space between two labels side by side. */
const SPACE = 1.4;
/** Two labels may share this many pixels up and down: a line's box is taller than its letters. */
const TOUCH = 1;
/** A label that would still share this much of its area, or of the other's, is dropped, if its kind may be. */
const LOST = 0.3;

interface Box { x: number; y: number; w: number; h: number }

function shared(a: Box, b: Box, dx: number, dy: number): number {
  // Side by side, words need a space between them to be told apart; one above another, they do not.
  const w = Math.min(a.x + dx + a.w, b.x + b.w) - Math.max(a.x + dx, b.x) + SPACE;
  const h = Math.min(a.y + dy + a.h, b.y + b.h) - Math.max(a.y + dy, b.y);
  return w <= 0 || h <= TOUCH ? 0 : w * h;
}

/** The area of a box that lies outside the stage. */
function outside(a: Box, dx: number, dy: number, stage: { width: number; height: number }): number {
  const w = Math.max(0, Math.min(a.x + dx + a.w, stage.width) - Math.max(a.x + dx, 0));
  const h = Math.max(0, Math.min(a.y + dy + a.h, stage.height) - Math.max(a.y + dy, 0));
  const lost = a.w * a.h - w * h;
  return lost <= TOUCH * Math.min(a.w, a.h) ? 0 : lost;
}

/** Where each piece goes. Pieces that stay, and those with nothing in their way, get no shift. */
export function declutter(pieces: Piece[], stage: { width: number; height: number }): Shift[] {
  const out: Shift[] = pieces.map(() => HOME);
  const placed: Box[] = [];
  const halos: Box[] = [];
  const movable: number[] = [];
  pieces.forEach((piece, k) => {
    if (piece.way) {
      movable.push(k);
      return;
    }
    placed.push(piece);
    if (piece.halo) {
      const w = Math.max(piece.w, piece.halo);
      const h = Math.max(piece.h, piece.halo);
      halos.push({ x: piece.x + (piece.w - w) / 2, y: piece.y + (piece.h - h) / 2, w, h });
    }
  });
  movable.sort((a, b) => pieces[a].way!.order - pieces[b].way!.order || a - b);

  for (const k of movable) {
    const piece = pieces[k];
    const way = piece.way!;
    const reach = way.reach * piece.h;
    // Only what is near enough to matter.
    const near = placed.filter((box) =>
      box.x < piece.x + piece.w + reach + GAP && box.x + box.w > piece.x - reach - GAP &&
      box.y < piece.y + piece.h + reach + GAP && box.y + box.h > piece.y - reach - GAP);
    const cost = (dx: number, dy: number): number => {
      let sum = outside(piece, dx, dy, stage);
      for (const box of near) sum += shared(piece, box, dx, dy);
      return sum;
    };
    const home = cost(0, 0);
    let best = { dx: 0, dy: 0 };
    let left = home;
    if (home > 0) {
      // How far in it has to come to be on the stage at all.
      const push = piece.x < 0 ? -piece.x : Math.min(0, stage.width - piece.x - piece.w);
      const allowed = (dx: number, dy: number): boolean =>
        way.inward && dx === push && push !== 0
          ? Math.abs(dy) <= reach + 0.01
          : Math.hypot(dx, dy) <= reach + 0.01 && (!way.only || dx === 0) && (way.only !== 'down' || dy >= 0);
      const discs = halos.filter((box) => box.x < piece.x + piece.w + reach && box.x + box.w > piece.x - reach && box.y < piece.y + piece.h + reach && box.y + box.h > piece.y - reach);
      // Clear places are ranked by how far they are, a place on a node's disc counting as further.
      const far = (dx: number, dy: number): number =>
        Math.hypot(dx, dy) + (discs.some((box) => shared(piece, box, dx, dy) > 0) ? reach : 0);
      // The moves that just clear one thing or another, across or up and down, and those together.
      const across = new Set<number>([0]);
      const along = new Set<number>([0]);
      for (const box of near) {
        across.add(box.x - GAP - piece.x - piece.w).add(box.x + box.w + GAP - piece.x);
        along.add(box.y - GAP - piece.y - piece.h).add(box.y + box.h + GAP - piece.y);
      }
      across.add(push);
      along.add(Math.max(0, -piece.y)).add(Math.min(0, stage.height - piece.y - piece.h));
      let rank = Infinity;
      let clear = false;
      const offer = (dx: number, dy: number, bonus = 0): void => {
        if (!allowed(dx, dy)) return;
        const c = cost(dx, dy);
        const r = far(dx, dy) - bonus;
        if (c === 0 ? !clear || r < rank : !clear && c < left * 0.75) {
          best = { dx, dy };
          left = c;
          if (c === 0) {
            clear = true;
            rank = r;
          }
        }
      };
      // The place it has now wins unless another is nearer by a few pixels.
      if (piece.held && !piece.held.hidden) offer(piece.held.dx, piece.held.dy, 4);
      for (const dx of across) for (const dy of along) if (dx !== 0 || dy !== 0) offer(dx, dy);
    }
    // Covered, as its reader or the other label's would see it: a long name can hide a short one whole.
    const covered = left > (way.slack ?? LOST) * piece.w * piece.h
      || near.some((box) => shared(piece, box, best.dx, best.dy) > LOST * Math.min(piece.w * piece.h, box.w * box.h));
    const hidden = !!way.drops && covered;
    if (hidden) best = { dx: 0, dy: 0 };
    out[k] = { ...best, hidden };
    if (!hidden) placed.push({ x: piece.x + best.dx, y: piece.y + best.dy, w: piece.w, h: piece.h });
  }
  return out;
}

/** How each kind of label may move, by its class. A kind that is not here stays where its view put it. */
const WAYS: Record<string, Way> = {
  'ap-badge': { order: 1, reach: 1.3 },
  'ap-pointer': { order: 2, reach: 3, only: 'vertical' },
  'ap-note': { order: 3, reach: 2.2 },
  'ap-range': { order: 4, reach: 3, only: 'down' },
  'ap-axis': { order: 5, reach: 2.2, only: 'vertical' },
  'ap-series': { order: 6, reach: 2.2 },
  'ap-weight': { order: 7, reach: 2 },
  'ap-point': { order: 8, reach: 2.6, drops: true },
  'ap-title': { order: 9, reach: 1.8, only: 'vertical', inward: true },
};

/** A number on an edge is part of the problem and always shown; words this long there, or beside a node, may give way. */
const WORDY = 5;
const GIVES_WAY = new Set(['ap-weight', 'ap-note']);

export function wayOf(classes: DOMTokenList | string[], text = ''): Way | null {
  for (const name of classes) {
    // The name of a box, written in it, is where it belongs.
    if (name === 'ap-inside') return null;
  }
  for (const name of classes) {
    if (!(name in WAYS)) continue;
    return GIVES_WAY.has(name) && text.length >= WORDY ? { ...WAYS[name], drops: true, slack: 0.12 } : WAYS[name];
  }
  return null;
}
