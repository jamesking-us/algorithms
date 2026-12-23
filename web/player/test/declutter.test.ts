import { describe, expect, it } from 'vitest';
import { declutter, wayOf, type Piece } from '../src/declutter';
import { indexStep } from '../src/scenes/labels';

const stage = { width: 400, height: 300 };
const free = { order: 1, reach: 3 };
const piece = (x: number, y: number, way: Piece['way'] = null, more: Partial<Piece> = {}): Piece => ({ x, y, w: 20, h: 10, way, ...more });
const at = (p: Piece, s: { dx: number; dy: number }) => ({ x: p.x + s.dx, y: p.y + s.dy, w: p.w, h: p.h });
const meets = (a: ReturnType<typeof at>, b: ReturnType<typeof at>) =>
  Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x) > 1 && Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y) > 1;

describe('declutter', () => {
  it('leaves labels alone when nothing is in their way', () => {
    expect(declutter([piece(10, 10), piece(100, 100, free)], stage)).toEqual([
      { dx: 0, dy: 0, hidden: false }, { dx: 0, dy: 0, hidden: false },
    ]);
  });

  it('moves the label that may move, by the least that clears the other', () => {
    const [fixed, moved] = declutter([piece(100, 100), piece(104, 107, free)], stage);
    expect(fixed).toEqual({ dx: 0, dy: 0, hidden: false });
    expect(moved.dx).toBe(0);
    expect(moved.dy).toBeCloseTo(4.5);
  });

  it('clears several labels at once, and the labels it has already moved', () => {
    const pieces = [piece(100, 100), piece(102, 102, free), piece(104, 104, free), piece(98, 98, free), piece(100, 109)];
    const shifts = declutter(pieces, stage);
    const boxes = pieces.map((p, k) => at(p, shifts[k]));
    for (let a = 0; a < boxes.length; a++) for (let b = a + 1; b < boxes.length; b++) {
      if (a !== 0 || b !== 4) expect(meets(boxes[a], boxes[b])).toBe(false);
    }
  });

  it('moves a pointer only up or down, and a range only down', () => {
    const [, vertical] = declutter([piece(100, 100), piece(116, 100, { ...free, only: 'vertical' })], stage);
    expect(vertical.dx).toBe(0);
    expect(Math.abs(vertical.dy)).toBeCloseTo(11.5);
    const [, down] = declutter([piece(100, 100), piece(100, 93, { ...free, only: 'down' })], stage);
    expect(down.dx).toBe(0);
    expect(down.dy).toBeCloseTo(18.5);
  });

  it('brings a label back inside the stage', () => {
    const [shift] = declutter([piece(390, 100, free)], stage);
    expect(shift.dx).toBe(-10);
  });

  it('keeps the place a label has while it is still clear, and goes home when it can', () => {
    const held = { dx: 0, dy: -12, hidden: false };
    const [, stays] = declutter([piece(100, 100), piece(100, 101, free, { held })], stage);
    expect(stays.dy).toBe(-12);
    const [home] = declutter([piece(100, 100, free, { held })], stage);
    expect(home.dy).toBe(0);
  });

  it('prefers a place off a node to one on it', () => {
    // Down is nearer, but the node's disc is there.
    const [, , moved] = declutter([piece(100, 100), piece(100, 122, null, { halo: 30 }), piece(100, 101, free)], stage);
    expect(moved.dy).toBeLessThan(0);
  });

  it('drops a name that has no clear place only when its kind may be dropped', () => {
    const wall = [0, 1, 2, 3, 4, 5, 6].flatMap((r) => [0, 1, 2, 3, 4, 5, 6].map((c) => piece(40 + c * 20, 70 + r * 10)));
    const near = { order: 1, reach: 1 };
    expect(declutter([...wall, piece(100, 100, near)], stage).at(-1)!.hidden).toBe(false);
    expect(declutter([...wall, piece(100, 100, { ...near, drops: true })], stage).at(-1)!.hidden).toBe(true);
  });

  it('pushes a name in from the edge and up off what is there', () => {
    const [, title] = declutter([piece(0, 100), piece(-12, 100, { order: 1, reach: 1.8, only: 'vertical', inward: true })], stage);
    expect(title.dx).toBe(12);
    expect(Math.abs(title.dy)).toBeGreaterThan(9);
  });

  it('knows which kinds move', () => {
    expect(wayOf(['ap-label', 'ap-weight'])).not.toBeNull();
    expect(wayOf(['ap-label', 'ap-cell'])).toBeNull();
  });
});

describe('indexStep', () => {
  it('writes every number where there is room and fewer where there is not', () => {
    expect(indexStep(10, 30, 9)).toBe(1);
    expect(indexStep(22, 9, 8)).toBe(2);
    expect(indexStep(100, 3, 8)).toBe(5);
  });
});
