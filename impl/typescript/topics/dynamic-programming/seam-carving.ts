// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const GONE = 0; // the grey level shown where removed columns used to be
const SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

/** How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour. */
function energy(image: number[][], r: number, c: number): number {
  const h = image.length;
  const w = image[0].length;
  const left = image[r][Math.max(c - 1, 0)];
  const right = image[r][Math.min(c + 1, w - 1)];
  const up = image[Math.max(r - 1, 0)][c];
  const down = image[Math.min(r + 1, h - 1)][c];
  return Math.abs(right - left) + Math.abs(down - up);
}

/** The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left. */
function above(cost: TracedGrid, r: number, c: number, w: number): number {
  let best = c;
  if (c > 0 && cost.value(r - 1, c - 1) < cost.value(r - 1, best)) {
    best = c - 1;
  }
  if (c + 1 < w && cost.value(r - 1, c + 1) < cost.value(r - 1, best)) {
    best = c + 1;
  }
  return best;
}

/** Fill the cost table for the current width and return the cheapest seam's column in every row. */
function findSeam(energies: number[][], cost: TracedGrid): number[] {
  const h = energies.length;
  const w = energies[0].length;
  for (let c = 0; c < w; c++) {
    cost.set(0, c, energies[0][c]);
  }
  for (let r = 1; r < h; r++) {
    for (let c = 0; c < w; c++) {
      cost.set(r, c, energies[r][c] + cost.value(r - 1, above(cost, r, c, w)));
    }
  }
  let end = 0;
  for (let c = 1; c < w; c++) {
    if (cost.value(h - 1, c) < cost.value(h - 1, end)) {
      end = c;
    }
  }
  const seam = new Array<number>(h).fill(0);
  seam[h - 1] = end;
  for (let r = h - 1; r > 0; r--) {
    seam[r - 1] = above(cost, r, seam[r], w);
  }
  return seam;
}

/**
 * Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed
 * so far show as GONE.
 */
function show(plane: TracedPlane, image: number[][], width: number, hi: number): void {
  const h = image.length;
  const w = image[0].length;

  function shade(x: number, y: number): number {
    const r = h - 1 - Math.min(h - 1, Math.trunc(y + 0.5));
    const c = Math.min(width - 1, Math.trunc(x + 0.5));
    return c < w ? image[r][c] : GONE;
  }

  plane.setField(SHARP * width, SHARP * h, shade, false, 0, hi);
}

/** Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed. */
function seamCarving(image: number[][], seams: number, picture: TracedPlane, heat: TracedPlane, cost: TracedGrid,
  t: Tracer): number[][] {
  const h = image.length;
  const width = image[0].length;
  const original = image.map(() => [...image[0].keys()]); // where each remaining pixel started
  const removed: number[][] = image.map(() => []);
  let hottest = 0;
  for (let k = 1; k <= seams; k++) {
    const w = image[0].length;
    const energies = image.map((row, r) => row.map((_, c) => energy(image, r, c)));
    if (k === 1) {
      hottest = Math.max(...energies.map((row) => Math.max(...row)));
    }
    show(heat, energies, width, hottest);
    const seam = findSeam(energies, cost);
    for (let r = 0; r < h; r++) {
      cost.mark(r, seam[r], 'path');
    }
    const line = seam.map((c, r): [number, number] => [c, h - 1 - r]);
    heat.path('seam', line, false, 'path');
    picture.path('seam', line, false, 'path');
    const total = cost.value(h - 1, seam[h - 1]);
    t.set('seam energy', total);
    t.note(`Seam ${k} costs ${total}: remove its pixel from every row`);
    for (let r = 0; r < h; r++) {
      removed[r].push(original[r][seam[r]]);
      image[r].splice(seam[r], 1);
      original[r].splice(seam[r], 1);
      cost.mark(r, seam[r], 'idle');
      cost.clear(r, w - 1);
    }
    picture.path('seam', []);
    heat.path('seam', []);
    show(picture, image, width, 9);
    picture.path('removed', [[w - 1.5, -0.5], [width - 0.5, -0.5], [width - 0.5, h - 0.5], [w - 1.5, h - 0.5]],
      false, 'rejected', true);
  }
  return removed;
}

/** The `count` columns whose energies add up to least, ties to the left, in left-to-right order. */
function cheapestColumns(energies: number[][], count: number): number[] {
  const totals = energies[0].map((_, c) => energies.reduce((sum, row) => sum + row[c], 0));
  const chosen: number[] = [];
  for (let n = 0; n < count; n++) {
    let pick = -1;
    for (let c = 0; c < totals.length; c++) {
      if (!chosen.includes(c) && (pick < 0 || totals[c] < totals[pick])) {
        pick = c;
      }
    }
    chosen.push(pick);
  }
  return chosen.sort((x, y) => x - y);
}

/** The energy, in the original image, of the pixels removed. */
function lost(energies: number[][], removed: number[][]): number {
  let total = 0;
  for (let r = 0; r < energies.length; r++) {
    for (const c of removed[r]) {
      total += energies[r][c];
    }
  }
  return total;
}

export function run(input: { image: number[][]; seams: number }, t: Tracer): void {
  t.legend('path', 'Seam');
  t.legend('rejected', 'Removed');
  const start = input.image.map((row) => [...row]);
  const h = start.length;
  const width = start[0].length;
  const seams = input.seams;
  const spec: PlaneSpec = { x_min: -0.5, x_max: width - 0.5, y_min: -0.5, y_max: h - 0.5 };
  const picture = t.plane('picture', spec);
  const heat = t.plane('energy', spec);
  const rowLabels = start.map((_, r) => String(r));
  const colLabels = start[0].map((_, c) => String(c));
  const cost = t.table('cost', rowLabels, colLabels);
  show(picture, start, width, 9);
  const image = start.map((row) => [...row]);
  const carved = seamCarving(image, seams, picture, heat, cost, t);

  // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
  const energies = start.map((row, r) => row.map((_, c) => energy(start, r, c)));
  const columns = cheapestColumns(energies, seams);
  const cropped = start.map(() => {
    const gone: number[] = [];
    for (let c = width - seams; c < width; c++) {
      gone.push(c);
    }
    return gone;
  });
  const dropped = start.map(() => [...columns]);
  t.set('energy lost by cropping', lost(energies, cropped));
  t.set('energy lost by dropping columns', lost(energies, dropped));
  t.set('energy lost by seams', lost(energies, carved));
  const narrow = width - seams;
  const kept = [cropped, dropped, carved].map((gone) =>
    start.map((row, r) => row.filter((_, c) => !gone[r].includes(c))));
  const across = 3 * narrow + 2; // three pictures with a column between each
  const side = t.plane('crop, columns, seams', { x_min: -0.5, x_max: across - 0.5, y_min: -2.5, y_max: h - 0.5 });

  function compared(x: number, y: number): number {
    const c = Math.min(across - 1, Math.trunc(x + 0.5));
    const row = Math.min(h + 1, Math.trunc(y + 2.5)); // rows 0 and 1 are blank, for the names
    if (row < 2 || c % (narrow + 1) === narrow) {
      return GONE;
    }
    return kept[Math.floor(c / (narrow + 1))][h + 1 - row][c % (narrow + 1)];
  }

  side.setField(SHARP * across, SHARP * (h + 2), compared, false, 0, 9);
  for (const [k, name] of ['cropped', 'columns', 'seams'].entries()) {
    side.add(k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, name, 'diamond');
  }
  t.note(`Left to right: cropped, ${seams} cheapest columns dropped, ${seams} seams carved`);
}
