// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
import type { TracedGrid, Tracer } from '#algoviz';

const STATES = ['frontier', 'active', 'tree', 'pivot', 'target']; // the colour of each triangle in turn

type Vertex = [number, number, number];

/** Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b. */
function edge(ax: number, ay: number, bx: number, by: number, px: number, py: number): number {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

/** Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden. */
export function drawTriangle(
  depth: TracedGrid, colour: TracedGrid, t: Tracer, name: string, state: string, corners: Vertex[],
): [number, number] {
  const [x0, y0, z0] = corners[0];
  let [x1, y1, z1] = corners[1];
  let [x2, y2, z2] = corners[2];
  let area = edge(x0, y0, x1, y1, x2, y2);
  if (area < 0) { // listed clockwise: swap two corners so that "inside" means left of every edge
    [x1, y1, z1, x2, y2, z2] = [x2, y2, z2, x1, y1, z1];
    area = -area;
  }
  if (area === 0) {
    return [0, 0]; // seen edge-on: it covers no area
  }
  const rows = depth.rows();
  const cols = depth.cols();
  const left = Math.max(Math.trunc(Math.min(x0, x1, x2)), 0);
  const right = Math.min(Math.trunc(Math.max(x0, x1, x2)), cols - 1);
  const bottom = Math.max(Math.trunc(Math.min(y0, y1, y2)), 0);
  const top = Math.min(Math.trunc(Math.max(y0, y1, y2)), rows - 1);

  let painted = 0;
  let hidden = 0;
  for (let py = top; py > bottom - 1; py--) {
    for (let px = left; px <= right; px++) {
      const cx = px + 0.5; // the pixel's centre
      const cy = py + 0.5;
      const w0 = edge(x1, y1, x2, y2, cx, cy);
      const w1 = edge(x2, y2, x0, y0, cx, cy);
      const w2 = edge(x0, y0, x1, y1, cx, cy);
      if (w0 < 0 || w1 < 0 || w2 < 0) {
        continue; // the centre is outside the triangle
      }
      // The weights say how near the centre is to each corner; they blend the corners' depths.
      const z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
      const r = rows - 1 - py;
      const stored = depth.getReal(r, px);
      if (z < stored) {
        depth.setReal(r, px, z);
        colour.setText(r, px, name);
        colour.mark(r, px, state);
        painted += 1;
      } else {
        hidden += 1;
      }
    }
  }
  t.set('painted', painted);
  t.set('hidden', hidden);
  return [painted, hidden];
}

interface Input {
  width: number;
  height: number;
  far: number;
  triangles: Vertex[][];
}

export function run(input: Input, t: Tracer): void {
  const width = input.width;
  const height = input.height;
  const far = input.far;
  const rows: string[] = [];
  for (let y = height - 1; y >= 0; y--) {
    rows.push(String(y));
  }
  const cols: string[] = [];
  for (let x = 0; x < width; x++) {
    cols.push(String(x));
  }
  const scene = t.plane('scene', { x_min: 0, x_max: width, y_min: 0, y_max: height });
  const triangles = input.triangles;
  triangles.forEach((corners, k) => {
    const name = String.fromCharCode(65 + k);
    const state = STATES[k % STATES.length];
    t.legend(state, `Triangle ${name}`);
    scene.path(name, corners.map(([x, y]) => [x, y]), true, state);
    const centre = scene.add((corners[0][0] + corners[1][0] + corners[2][0]) / 3.0,
      (corners[0][1] + corners[1][1] + corners[2][1]) / 3.0, name, 'diamond');
    scene.mark(centre, state);
  });
  // Every pixel starts as far away as anything can be, with no colour.
  const values: number[][] = [];
  for (let y = 0; y < height; y++) {
    values.push(new Array<number>(width).fill(far));
  }
  const depth = t.grid('depth', { values, row_labels: rows, col_labels: cols });
  const colour = t.table('colour', rows, cols);
  triangles.forEach((corners, k) => {
    const name = String.fromCharCode(65 + k);
    t.note(`Draw triangle ${name}`);
    drawTriangle(depth, colour, t, name, STATES[k % STATES.length], corners.map(([x, y, z]) => [x, y, z]));
  });
}
