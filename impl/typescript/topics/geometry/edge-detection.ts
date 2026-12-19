// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
import { Prng, fmath, type TracedPlane, type Tracer } from '#algoviz';

const GAUSS = [[1, 2, 1], [2, 4, 2], [1, 2, 1]]; // weights out of 16
const SOBEL_X = [[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]];
const SOBEL_Y = [[-1, -2, -1], [0, 0, 0], [1, 2, 1]];
const TAN_22_5 = 0.41421356237309503; // tan(22.5 degrees): below this slope the gradient counts as horizontal
const TAN_67_5 = 2.414213562373095; // tan(67.5 degrees): above this it counts as vertical
const ANGLES = 12; // theta = 0, 15, ..., 165 degrees
const STEP = 15;
const SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks
const COS: number[] = [];
const SIN: number[] = [];
for (let k = 0; k < ANGLES; k++) {
  COS.push(fmath.cos(k * fmath.PI / ANGLES));
  SIN.push(fmath.sin(k * fmath.PI / ANGLES));
}

/** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let r = x > 1.0 ? x : 1.0;
  while (true) {
    const nxt = 0.5 * (r + x / r);
    if (nxt >= r) {
      return r;
    }
    r = nxt;
  }
}

/** A value that is never negative, rounded to one decimal place for display. */
function tenths(value: number): number {
  return Math.trunc(value * 10.0 + 0.5) / 10.0;
}

/** The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0. */
function filtered(image: number[][], kernel: number[][], scale: number): number[][] {
  const h = image.length;
  const w = image[0].length;
  const out = image.map((row) => row.map((v) => (scale > 1.0 ? v : 0.0)));
  for (let r = 1; r < h - 1; r++) {
    for (let c = 1; c < w - 1; c++) {
      let total = 0.0;
      for (let i = 0; i < 3; i++) {
        for (let j = 0; j < 3; j++) {
          total += kernel[i][j] * image[r - 1 + i][c - 1 + j];
        }
      }
      out[r][c] = total / scale;
    }
  }
  return out;
}

/** The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions. */
function across(gx: number, gy: number): [number, number] {
  const ax = Math.abs(gx);
  const ay = Math.abs(gy);
  if (ay <= TAN_22_5 * ax) {
    return [0, 1]; // the gradient runs left to right: the edge is vertical
  }
  if (ay >= TAN_67_5 * ax) {
    return [1, 0]; // the gradient runs up and down: the edge is horizontal
  }
  return gx * gy > 0.0 ? [1, 1] : [1, -1];
}

/**
 * Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
 * across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
 */
function thin(magnitude: number[][], gx: number[][], gy: number[][]): number[][] {
  const h = magnitude.length;
  const w = magnitude[0].length;
  const out = magnitude.map((row) => row.map(() => 0.0));
  for (let r = 1; r < h - 1; r++) {
    for (let c = 1; c < w - 1; c++) {
      const [dr, dc] = across(gx[r][c], gy[r][c]);
      const m = magnitude[r][c];
      if (m > magnitude[r - dr][c - dc] && m >= magnitude[r + dr][c + dc]) {
        out[r][c] = m;
      }
    }
  }
  return out;
}

/** Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels. */
function hysteresis(picture: TracedPlane, thinned: number[][], low: number, high: number, t: Tracer): [number, number][] {
  const h = thinned.length;
  const w = thinned[0].length;
  const point = thinned.map((row) => row.map(() => -1));
  const strong: number[] = [];
  const weak: number[] = [];
  for (let r = 0; r < h; r++) {
    for (let c = 0; c < w; c++) {
      if (thinned[r][c] >= low) {
        point[r][c] = picture.add(c, h - 1 - r);
        (thinned[r][c] >= high ? strong : weak).push(point[r][c]);
      }
    }
  }
  picture.markAll(strong, 'done');
  picture.markAll(weak, 'frontier');
  t.set('strong', strong.length);
  t.set('weak', weak.length);
  t.note('Keep each weak pixel that a chain of weak pixels joins to a strong one');
  const kept = thinned.map((row) => row.map((v) => v >= high));
  const queue: [number, number][] = [];
  for (let r = 0; r < h; r++) {
    for (let c = 0; c < w; c++) {
      if (kept[r][c]) {
        queue.push([r, c]);
      }
    }
  }
  for (let i = 0; i < queue.length; i++) {
    const [r, c] = queue[i];
    for (const dr of [-1, 0, 1]) {
      for (const dc of [-1, 0, 1]) {
        const nr = r + dr;
        const nc = c + dc;
        if (nr >= 0 && nr < h && nc >= 0 && nc < w && point[nr][nc] >= 0 && !kept[nr][nc]) {
          kept[nr][nc] = true;
          picture.mark(point[nr][nc], 'done');
          queue.push([nr, nc]);
        }
      }
    }
  }
  const lonely: number[] = [];
  const edges: [number, number][] = [];
  for (let r = 0; r < h; r++) {
    for (let c = 0; c < w; c++) {
      if (point[r][c] >= 0 && !kept[r][c]) {
        lonely.push(point[r][c]);
      }
      if (point[r][c] >= 0 && kept[r][c]) {
        edges.push([r, c]);
      }
    }
  }
  if (lonely.length > 0) {
    picture.markAll(lonely, 'rejected');
    picture.removeAll(lonely);
  }
  t.set('edge pixels', strong.length + weak.length - lonely.length);
  return edges;
}

/** The smallest whole number at least as large as the image's diagonal: no rho is larger. */
function reach(h: number, w: number): number {
  let d = 0;
  while (d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1)) {
    d += 1;
  }
  return d;
}

/** Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1]. */
function hough(votes: TracedPlane, edges: [number, number][], h: number, w: number, t: Tracer): number[][] {
  const lowest = 1 - w; // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
  const bins = reach(h, w) - lowest + 1;
  const acc: number[][] = [];
  for (let k = 0; k < ANGLES; k++) {
    acc.push(new Array<number>(bins).fill(0));
  }
  edges.forEach(([r, c], n) => {
    const x = c;
    const y = h - 1 - r;
    for (let k = 0; k < ANGLES; k++) {
      const rho = x * COS[k] + y * SIN[k];
      acc[k][Math.floor(rho + 0.5) - lowest] += 1;
    }
    if (n + 1 === edges.length || edges[n + 1][0] !== r) { // show the votes after each row of the image
      votes.setField(ANGLES, bins, (a, p) => acc[Math.floor(Math.trunc(a + 0.5) / STEP)][Math.trunc(p - lowest + 0.5)],
        false, 0, h);
      t.set('votes cast', (n + 1) * ANGLES);
    }
  });
  return acc;
}

/**
 * Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already
 * taken (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
 */
function strongest(acc: number[][], count: number, least: number): [number, number][] {
  const taken: [number, number][] = [];
  for (let i = 0; i < count; i++) {
    let pick: [number, number] | null = null;
    let most = least - 1;
    for (let k = 0; k < ANGLES; k++) {
      for (let b = 0; b < acc[k].length; b++) {
        let near = false;
        for (const [tk, tb] of taken) {
          const dk = (k - tk + ANGLES) % ANGLES;
          if ((dk <= 1 || dk === ANGLES - 1) && Math.abs(b - tb) <= 1) {
            near = true;
          }
        }
        if (acc[k][b] > most && !near) {
          pick = [k, b];
          most = acc[k][b];
        }
      }
    }
    if (pick === null) {
      break;
    }
    taken.push(pick);
  }
  return taken;
}

interface Input {
  image: number[][];
  noise?: number;
  seed?: number;
  low: number;
  high: number;
  lines: number;
  votes: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Edge');
  t.legend('frontier', 'Weak, not yet joined');
  t.legend('rejected', 'Weak, alone');
  t.legend('target', 'Line found');
  const image = input.image.map((row) => [...row]);
  const h = image.length;
  const w = image[0].length;
  if ((input.noise ?? 0) > 0) {
    const prng = new Prng(input.seed!);
    const spread = input.noise!;
    for (let r = 0; r < h; r++) {
      for (let c = 0; c < w; c++) {
        const shaken = image[r][c] + prng.nextInt(2 * spread + 1) - spread;
        image[r][c] = Math.min(9, Math.max(0, Math.trunc(shaken)));
      }
    }
  }
  const picture = t.plane('picture', { x_min: -0.5, x_max: w - 0.5, y_min: -0.5, y_max: h - 0.5 });
  const votes = t.plane('votes', {
    x_min: 0, x_max: (ANGLES - 1) * STEP, y_min: 1 - w, y_max: reach(h, w),
    x_label: 'theta (degrees)', y_label: 'rho',
  });

  /** Colour the picture with a, row 0 along the top, each pixel a square block, to one decimal place. */
  const show = (a: number[][], hi: number): void => {
    picture.setField(SHARP * w, SHARP * h,
      (x, y) => tenths(a[h - 1 - Math.min(h - 1, Math.trunc(y + 0.5))][Math.min(w - 1, Math.trunc(x + 0.5))]), false, 0, hi);
  };

  show(image, 9);
  t.note('Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less');
  const blurred = filtered(image, GAUSS, 16.0);
  show(blurred, 9);
  const gx = filtered(blurred, SOBEL_X, 1.0);
  const gy = filtered(blurred, SOBEL_Y, 1.0);
  const magnitude = gx.map((row, r) => row.map((_, c) => squareRoot(gx[r][c] * gx[r][c] + gy[r][c] * gy[r][c])));
  t.note('Sobel: the gradient\'s strength at each pixel');
  show(magnitude, 36);
  t.note('Keep only pixels at least as strong as both neighbours across the edge');
  const thinned = thin(magnitude, gx, gy);
  show(thinned, 36);
  t.set('low', input.low);
  t.set('high', input.high);
  const edges = hysteresis(picture, thinned, input.low, input.high, t);
  show(image, 9);

  t.note('Hough: each edge pixel votes for every line through it, one per angle');
  const acc = hough(votes, edges, h, w, t);
  for (const [k, b] of strongest(acc, input.lines, input.votes)) {
    const rho = b + 1 - w;
    const found = votes.add(k * STEP, rho, `${acc[k][b]} votes`, 'diamond');
    votes.mark(found, 'target');
    let ends: [number, number][];
    if (Math.abs(SIN[k]) >= Math.abs(COS[k])) { // closer to horizontal: run across from left to right
      ends = [[-0.5, (rho + 0.5 * COS[k]) / SIN[k]], [w - 0.5, (rho - (w - 0.5) * COS[k]) / SIN[k]]];
    } else {
      ends = [[(rho + 0.5 * SIN[k]) / COS[k], -0.5], [(rho - (h - 0.5) * SIN[k]) / COS[k], h - 0.5]];
    }
    picture.path(`theta ${k * STEP}, rho ${rho}`, ends, false, 'target');
  }
}
