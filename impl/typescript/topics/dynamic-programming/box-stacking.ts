// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
import type { TracedGrid, Tracer } from '#algoviz';

const HEIGHT = 0; // the columns of the table
const WIDTH = 1;
const DEPTH = 2;
const BEST = 3;

type Rotation = [number, number, number, string];

/**
 * Each box three ways up: [height, width, depth, name] with width <= depth, widest base first.
 * The rotations of box A are called A1, A2 and A3.
 */
function rotations(boxes: number[][]): Rotation[] {
  const found: Rotation[] = [];
  for (const [b, [x, y, z]] of boxes.entries()) {
    const ways: [number, number, number][] = [[x, y, z], [y, x, z], [z, x, y]];
    for (const [r, [height, p, q]] of ways.entries()) {
      found.push([height, Math.min(p, q), Math.max(p, q), `${String.fromCharCode('A'.charCodeAt(0) + b)}${r + 1}`]);
    }
  }
  // Stable: rotations with the same base keep the order in which they were made.
  return found.sort((u, v) => v[1] - u[1] || v[2] - u[2]);
}

/** Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first. */
export function boxStacking(table: TracedGrid, t: Tracer): number[] {
  const n = table.rows();
  const below = new Array<number>(n).fill(-1); // the rotation under row i in its tallest stack, or -1 if it stands on the floor
  for (let i = 0; i < n; i++) {
    const height = table.get(i, HEIGHT);
    const width = table.get(i, WIDTH);
    const depth = table.get(i, DEPTH);
    let best = height; // on the floor
    for (let j = 0; j < i; j++) { // only rows above have a wider base
      const belowWidth = table.get(j, WIDTH);
      const belowDepth = table.get(j, DEPTH);
      if (belowWidth > width && belowDepth > depth) {
        const candidate = table.get(j, BEST) + height; // on top of the best stack ending in rotation j
        if (candidate > best) {
          best = candidate;
          below[i] = j;
        }
      }
    }
    table.set(i, BEST, best);
  }

  let top = 0;
  for (let i = 1; i < n; i++) {
    if (table.value(i, BEST) > table.value(top, BEST)) {
      top = i;
    }
  }
  t.set('tallest', table.value(top, BEST));

  const stack: number[] = [];
  let k = top;
  while (k !== -1) {
    for (let c = 0; c < 4; c++) {
      table.mark(k, c, 'path');
    }
    stack.push(k);
    k = below[k];
  }
  stack.reverse();
  return stack;
}

/** Draw the stack from the side: each box as a rectangle as wide as its base, centred. */
function draw(table: TracedGrid, names: string[], stack: number[], t: Tracer): void {
  const reach = Math.floor(table.value(stack[0], WIDTH) / 2) + 1; // the bottom box is the widest
  const plane = t.plane('stack', {
    x_min: -reach, x_max: reach, y_min: 0, y_max: table.value(stack[stack.length - 1], BEST),
    x_label: 'width', y_label: 'height',
  });
  let floor = 0;
  for (const k of stack) {
    const half = table.value(k, WIDTH) / 2;
    const top = floor + table.value(k, HEIGHT);
    plane.path(names[k], [[-half, floor], [half, floor], [half, top], [-half, top]], true, 'path');
    floor = top;
  }
}

export function run(input: { boxes: number[][] }, t: Tracer): void {
  const found = rotations(input.boxes);
  const names = found.map(([, , , name]) => name);
  const table = t.grid('boxes', {
    values: found.map(([h, w, d]) => [h, w, d, null]),
    row_labels: names,
    col_labels: ['height', 'width', 'depth', 'tallest stack'],
  });
  const stack = boxStacking(table, t);
  draw(table, names, stack, t);
}
