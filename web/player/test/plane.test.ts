import { describe, expect, it } from 'vitest';

import { apply, emptyState } from '../src/model';
import { fieldAt, formatNumber, placeTags, rampKind, rampPosition, tagCentre, type PlaneField, type PlaneState, type PlotState, type Tag } from '../src/plane';
import type { TraceEvent } from '../src/trace';

function run(events: TraceEvent[]) {
  const state = emptyState();
  for (const event of events) apply(state, event);
  return state;
}

const NEW: TraceEvent = { op: 'plane.new', id: 'p', x_min: 0, x_max: 2, y_min: 0, y_max: 1, x_label: null, y_label: null };

describe('plane', () => {
  it('adds, moves, marks and removes points', () => {
    const state = run([
      NEW,
      { op: 'plane.add', id: 'p', point: 0, x: 0.5, y: 0.5, label: null, shape: 'dot' },
      { op: 'plane.add', id: 'p', point: 1, x: 1, y: 0.25, label: 'c', shape: 'diamond' },
      { op: 'plane.add', id: 'p', point: 2, x: 2, y: 1, label: null, shape: 'dot' },
      { op: 'plane.move', id: 'p', point: 1, x: 1.5, y: 0.75 },
      { op: 'plane.mark', id: 'p', points: [0, 2], state: 'active' },
      { op: 'plane.mark', id: 'p', points: [2], state: 'idle' },
      { op: 'plane.group', id: 'p', point: 1, group: 3 },
      { op: 'plane.probe', id: 'p', point: 1 },
      { op: 'plane.remove', id: 'p', points: [0] },
    ]);
    const plane = state.structures.p as PlaneState;
    expect(plane.points.map((point) => point.id)).toEqual([1, 2]);
    expect(plane.points[0]).toMatchObject({ x: 1.5, y: 0.75, label: 'c', shape: 'diamond', group: 3, state: null });
    expect(plane.points[1].state).toBeNull();
    expect(state.counters.evaluations).toBe(1);
  });

  it('interpolates the field between lattice points', () => {
    const state = run([NEW, { op: 'plane.field', id: 'p', cols: 3, rows: 2, values: [0, 1, 2, 10, 11, 12], relief: true }]);
    const plane = state.structures.p as PlaneState;
    expect(plane.field).toMatchObject({ min: 0, max: 12, relief: true });
    expect(fieldAt(plane, 0, 0)).toBe(0);
    expect(fieldAt(plane, 2, 1)).toBe(12);
    expect(fieldAt(plane, 1, 0.5)).toBeCloseTo(6);
    expect(fieldAt(plane, 0.5, 0)).toBeCloseTo(0.5);
    expect(fieldAt(plane, 99, 99)).toBe(12); // positions outside are clamped to the edge
  });

  it('replaces, extends and removes paths without touching earlier states', () => {
    const state = run([NEW, { op: 'plane.path', id: 'p', name: 'trail', points: [[0, 0]], closed: false, state: null }]);
    const before = structuredClone(state);
    apply(state, { op: 'plane.extend', id: 'p', name: 'trail', x: 1, y: 1 });
    apply(state, { op: 'plane.extend', id: 'p', name: 'other', x: 2, y: 0 });
    const plane = state.structures.p as PlaneState;
    expect(plane.paths.trail.points).toEqual([[0, 0], [1, 1]]);
    expect(plane.paths.other.points).toEqual([[2, 0]]);
    expect(plane.paths.trail.revision).toBeGreaterThan((before.structures.p as PlaneState).paths.trail.revision);
    expect((before.structures.p as PlaneState).paths.trail.points).toEqual([[0, 0]]);
    apply(state, { op: 'plane.path', id: 'p', name: 'trail', points: [], closed: false, state: null });
    expect((state.structures.p as PlaneState).paths.trail).toBeUndefined();
  });
});

describe('plot', () => {
  it('collects series and tracks their extent', () => {
    const state = run([
      { op: 'plot.new', id: 'c', series: ['best', 'mean'], x_label: 'generation', y_label: null },
      { op: 'plot.add', id: 'c', series: 'best', x: 0, y: 0.5 },
      { op: 'plot.add', id: 'c', series: 'mean', x: 0, y: -0.25 },
      { op: 'plot.add', id: 'c', series: 'best', x: 1, y: 0.75 },
      { op: 'plot.add', id: 'c', series: 'unknown', x: 9, y: 9 },
    ]);
    const plot = state.structures.c as PlotState;
    expect(plot.series[0].points).toEqual([[0, 0.5], [1, 0.75]]);
    expect(plot.series[1].points).toEqual([[0, -0.25]]);
    expect(plot.extent).toEqual({ xMin: 0, xMax: 1, yMin: -0.25, yMax: 0.75 });
  });
});

describe('formatNumber', () => {
  it('keeps integers and shortens everything else to four significant figures', () => {
    expect(formatNumber(12)).toBe('12');
    expect(formatNumber(0.70736512)).toBe('0.7074');
    expect(formatNumber(0.5)).toBe('0.5');
    expect(formatNumber(1234.5678)).toBe('1235');
    expect(formatNumber(12345.678)).toBe('12346');
    expect(formatNumber(62.8125)).toBe('62.81');
    expect(formatNumber('abc')).toBe('abc');
  });

  it('keeps integers exact, however large', () => {
    expect(formatNumber(9007199254740991)).toBe('9007199254740991');
    expect(formatNumber(-40)).toBe('-40');
  });

  it('never writes an exponent, and writes a value that is zero at its precision as 0', () => {
    expect(formatNumber(1.733e-17)).toBe('0');
    expect(formatNumber(-4.4e-16)).toBe('0');
    expect(formatNumber(2.0950605046365922e-6)).toBe('0.0000021');
    expect(formatNumber(-3.109420242797256e-5)).toBe('-0.00003109');
    expect(formatNumber(0.1 + 0.2)).toBe('0.3');
    expect(formatNumber(2.9999999999)).toBe('3');
    for (const value of [1e-30, 3.3e-9, 7.1e-7, 0.000123456, 1.5e-4, 123.456, 98765.4321]) {
      expect(formatNumber(value)).not.toMatch(/e/);
    }
  });

  it('drops trailing zeros rather than padding', () => {
    expect(formatNumber(0.25)).toBe('0.25');
    expect(formatNumber(1.5)).toBe('1.5');
  });
});

describe('net', () => {
  it('keeps weights through a clear and tracks the largest magnitudes', () => {
    const state = run([
      { op: 'net.new', id: 'n', layers: [2, 2, 1], inputs: ['x', 'y'], outputs: null },
      { op: 'net.weights', id: 'n', layer: 1, weights: [[0.5, -2], [1, 1]], biases: [0, 0.25] },
      { op: 'net.activate', id: 'n', layer: 0, values: [1, 0] },
      { op: 'net.activate', id: 'n', layer: 1, values: [0.4, 0.7] },
      { op: 'net.error', id: 'n', layer: 2, values: [-0.75] },
      { op: 'net.clear', id: 'n' },
      { op: 'net.weights', id: 'n', layer: 2, weights: [[0.1, 0.2]], biases: [3] },
    ]);
    const net = state.structures.n as import('../src/net').NetState;
    expect(net.weights[1]).toEqual([[0.5, -2], [1, 1]]);
    expect(net.biases[2]).toEqual([3]);
    expect(net.activations).toEqual([null, null, null]);
    expect(net.errors).toEqual([null, null, null]);
    expect(net.extent).toEqual({ weight: 2, error: 0.75 });
  });
});

describe('captions that start with a chosen name', () => {
  it('keep a point label as written, but capitalise words of their own', async () => {
    const { describe: caption } = await import('../src/narrate');
    const events: TraceEvent[] = [
      NEW,
      { op: 'plane.add', id: 'p', point: 0, x: 0.5, y: 0.5, label: 'l:4', shape: 'dot' },
      { op: 'plane.add', id: 'p', point: 1, x: 1, y: 0.5, label: null, shape: 'dot' },
      { op: 'plane.mark', id: 'p', points: [0], state: 'done' },
      { op: 'plane.mark', id: 'p', points: [1], state: 'done' },
    ];
    const state = emptyState();
    const captions: string[] = [];
    for (const event of events) {
      const before = structuredClone(state);
      apply(state, event);
      captions.push(caption(event, before, state));
    }
    expect(captions[3].startsWith('l:4')).toBe(true);
    expect(captions[4].charAt(0)).toBe(captions[4].charAt(0).toUpperCase());
  });
});

describe('chart vertical scale', () => {
  it('starts at zero for values that spread from near it', async () => {
    const { verticalScale } = await import('../src/scenes/plot');
    expect(verticalScale(0.4, 12)).toEqual({ yMin: 0, yMax: 12 });
    expect(verticalScale(-2, 5)).toEqual({ yMin: -2, yMax: 5 });
    expect(verticalScale(0, 0)).toEqual({ yMin: 0, yMax: 1 });
  });

  it('spans just values bunched far from zero, out to round numbers', async () => {
    const { verticalScale } = await import('../src/scenes/plot');
    expect(verticalScale(3, 3.142857)).toEqual({ yMin: 3, yMax: 3.2 });
    expect(verticalScale(96.2, 99.7)).toEqual({ yMin: 96, yMax: 100 });
  });
});

describe('path names in captions', () => {
  it('take an article unless they read like a label', async () => {
    const { pathName } = await import('../src/narrate');
    expect(pathName('hull')).toBe('the hull');
    expect(pathName('RK4 orbit')).toBe('the RK4 orbit');
    expect(pathName('B3')).toBe('B3');
    expect(pathName('R1')).toBe('R1');
  });
});

describe('captions for table reads', () => {
  it('round a long decimal the way the cell shows it', async () => {
    const { describe: caption } = await import('../src/narrate');
    const { Model } = await import('../src/model');
    const events = [
      { op: 'grid.new', id: 'ratings', rows: 1, cols: 1, walls: [], row_labels: ['A'], col_labels: ['rating'] },
      { op: 'grid.set', id: 'ratings', r: 0, c: 0, value: 1563.6667107820024 },
      { op: 'grid.get', id: 'ratings', r: 0, c: 0 },
    ] as never[];
    const model = new Model(events);
    const before = structuredClone(model.stateAt(2));
    expect(caption(events[2], before, model.stateAt(3))).toBe('Read ratings[rating] = 1564');
  });
});

describe('rampKind', () => {
  const field = (min: number, max: number, fixed = true): PlaneField => ({ cols: 2, rows: 2, values: [min, max, min, max], relief: false, min, max, fixed, revision: 1 });

  it('draws a fixed-scale field in a plane without axes as a picture, in greys', () => {
    expect(rampKind({ xLabel: null, yLabel: null, field: field(0, 9) })).toBe('picture');
    // An image with a darker gutter between its parts is still a picture.
    expect(rampKind({ xLabel: null, yLabel: null, field: field(-0.5, 1) })).toBe('picture');
  });

  it('draws a fixed-scale field that spans zero about evenly with a diverging ramp, zero in the middle', () => {
    const residual = field(-2.25, 2.25);
    expect(rampKind({ xLabel: null, yLabel: null, field: residual })).toBe('diverging');
    expect(rampPosition('diverging', residual, 0)).toBe(0.5);
    expect(rampPosition('diverging', residual, -2.25)).toBe(0);
    expect(rampPosition('diverging', residual, 2.25)).toBe(1);
  });

  it('keeps the usual ramp for maps with axes, fitted scales and landscapes', () => {
    expect(rampKind({ xLabel: 'x', yLabel: 'y', field: field(0, 1) })).toBe('sequential');
    expect(rampKind({ xLabel: null, yLabel: null, field: field(0, 9, false) })).toBe('sequential');
    expect(rampKind({ xLabel: null, yLabel: null, field: { ...field(-1, 1), relief: true } })).toBe('sequential');
    expect(rampKind({ xLabel: null, yLabel: null, field: null })).toBe('sequential');
  });
});

describe('formatNumber and exponents', () => {
  it('never writes a number in exponent notation', () => {
    for (const value of [5e-4, 5e-7, 1.5e-12, 1e21, -3e25, 123456.789, 0.000123]) expect(formatNumber(value)).not.toMatch(/e/);
  });
});

describe('names beside points', () => {
  const tag = (x: number, y: number, side = 0): Tag => ({ x, y, half: 0.3, tall: 0.15, radius: 0.17, lift: 0.46, side });
  const apart = (tags: Tag[], sides: number[]): boolean =>
    tags.every((a, i) => tags.every((b, j) => {
      if (j <= i) return true;
      const [p, q] = [tagCentre(a, sides[i]), tagCentre(b, sides[j])];
      return Math.abs(p.x - q.x) >= a.half + b.half || Math.abs(p.y - q.y) >= a.tall + b.tall;
    }));

  it('go above their points when there is room', () => {
    expect(placeTags([tag(0, 0), tag(3, 0), tag(0, 3)])).toEqual([0, 0, 0]);
  });

  it('take another side rather than lie on a neighbour', () => {
    // Side by side and closer than a name is wide: both names above would overlap.
    const tags = [tag(0, 0), tag(0.4, 0)];
    const sides = placeTags(tags);
    expect(sides[0]).toBe(0);
    expect(sides[1]).not.toBe(0);
    expect(apart(tags, sides)).toBe(true);
    const three = [tag(0, 0), tag(0.45, 0.05), tag(0.9, 0)];
    expect(apart(three, placeTags(three))).toBe(true);
  });

  it('do not lie on another point', () => {
    // The second point is where the first one's name would go.
    expect(placeTags([tag(0, 0), tag(0, 0.5)])[0]).not.toBe(0);
  });

  it('keep the side they have while it is free', () => {
    expect(placeTags([tag(0, 0, 2), tag(5, 5, 1)])).toEqual([2, 1]);
  });
});
