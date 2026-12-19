// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
import type { TracedGrid, Tracer } from '#algoviz';

const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
const SHARES = [[0, 1, 7], [1, -1, 3], [1, 0, 5], [1, 1, 1]]; // (down, right, sixteenths) for each neighbour
const DETAILED_ROWS = 2; // rows shown pixel by pixel; the rest are shown a row at a time
const GAP = -0.5; // the shade of the border between the four pictures
const SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

/** White where the grey is at least one half, black elsewhere. */
function threshold(grey: number[][]): number[][] {
  return grey.map((row) => row.map((v) => (v >= 0.5 ? 1.0 : 0.0)));
}

/** White where the grey is above the pixel's own threshold from the tiled Bayer matrix. */
function ordered(grey: number[][]): number[][] {
  return grey.map((row, r) => row.map((v, c) => (v > (BAYER[r % 4][c % 4] + 0.5) / 16.0 ? 1.0 : 0.0)));
}

/** Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image. */
function diffuse(buffer: TracedGrid, t: Tracer, h: number, w: number, shown: number[][],
  update: () => void): number[][] {
  const work: number[][] = [];
  const out: number[][] = [];
  for (let r = 0; r < h; r++) {
    const row: number[] = [];
    for (let c = 0; c < w; c++) {
      row.push(buffer.realValue(r, c));
    }
    work.push(row);
    out.push(new Array<number>(w).fill(0.0));
  }
  for (let r = 0; r < h; r++) {
    const detailed = r < DETAILED_ROWS;
    if (r === DETAILED_ROWS) {
      t.note('The other rows go the same way; each is shown when it is done');
    }
    if (!detailed) {
      t.pause();
    }
    for (let c = 0; c < w; c++) {
      const old = work[r][c];
      const now = old >= 0.5 ? 1.0 : 0.0;
      const error = old - now;
      out[r][c] = now;
      buffer.setReal(r, c, now);
      buffer.mark(r, c, now === 1.0 ? 'visited' : 'done');
      for (const [down, right, share] of SHARES) {
        const nr = r + down;
        const nc = c + right;
        if (nr < h && nc >= 0 && nc < w) {
          work[nr][nc] += error * share / 16.0;
          buffer.setReal(nr, nc, work[nr][nc]);
        }
      }
    }
    if (!detailed) {
      t.resume();
      for (let c = 0; c < w; c++) {
        buffer.setReal(r, c, out[r][c]);
        buffer.mark(r, c, out[r][c] === 1.0 ? 'visited' : 'done');
      }
    }
    for (let c = 0; c < w; c++) {
      shown[r][c] = out[r][c];
    }
    update();
  }
  return out;
}

/** The share of white pixels, in percent, rounded down. */
function whiteShare(picture: number[][]): number {
  let white = 0;
  for (const row of picture) {
    for (const v of row) {
      if (v === 1.0) {
        white += 1;
      }
    }
  }
  return Math.floor(white * 100 / (picture.length * picture[0].length));
}

interface Input {
  levels: number;
  image: number[][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'White');
  t.legend('done', 'Black');
  const levels = input.levels;
  const grey = input.image.map((row) => row.map((x) => x / levels));
  const h = grey.length;
  const w = grey[0].length;
  const blank = (): number[][] => grey.map((row) => row.map(() => GAP));
  // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
  // between them and a row above each pair for its name.
  const quadrants: number[][][] = [grey, blank(), blank(), blank()];
  const mosaic = t.plane('pictures', { x_min: -0.5, x_max: 2 * w + 0.5, y_min: -0.5, y_max: 2 * h + 1.5 });

  const shade = (x: number, y: number): number => {
    const c = Math.min(2 * w, Math.trunc(x + 0.5));
    const row = Math.min(2 * h + 1, Math.trunc(y + 0.5));
    if (c === w || row === h || row === 2 * h + 1) {
      return GAP;
    }
    const picture = quadrants[(row > h ? 0 : 2) + (c > w ? 1 : 0)];
    const value = picture[row > h ? 2 * h - row : h - 1 - row][c > w ? c - w - 1 : c];
    return value > 0.0 ? Math.trunc(value * 100.0 + 0.5) / 100.0 : value; // to two places, for display
  };

  const update = (): void => {
    mosaic.setField(SHARP * (2 * w + 1), SHARP * (2 * h + 2), shade, false, GAP, 1.0);
  };

  ['grey', 'threshold', 'Bayer 4x4', 'error diffusion'].forEach((name, k) => {
    mosaic.add((w + 1) * (k % 2) + (w - 1) / 2.0, k < 2 ? 2 * h + 1 : h, name, 'diamond');
  });
  update();
  t.set('grey', whiteShareOfGrey(grey));

  quadrants[1] = threshold(grey);
  update();
  t.set('threshold', whiteShare(quadrants[1]));
  t.note('Threshold at one half: every shade becomes black or white, and the steps between them are lost');

  quadrants[2] = ordered(grey);
  update();
  t.set('Bayer', whiteShare(quadrants[2]));
  t.note('Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix');

  t.note('Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below');
  const buffer = t.grid('buffer', {
    values: grey, row_labels: grey.map((_, r) => String(r)), col_labels: grey[0].map((_, c) => String(c)),
  });
  const out = diffuse(buffer, t, h, w, quadrants[3], update);
  t.set('diffusion', whiteShare(out));
}

/** The average grey, in percent of white, rounded down. */
function whiteShareOfGrey(grey: number[][]): number {
  let total = 0.0;
  for (const row of grey) {
    for (const v of row) {
      total += v;
    }
  }
  return Math.trunc(total * 100.0 / (grey.length * grey[0].length));
}
