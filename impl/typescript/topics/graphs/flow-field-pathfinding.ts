// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
import type { TracedGrid, TracedPlane, Tracer } from '#algoviz';

const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // up, right, down, left: the order ties are broken in
const ARROWS = ['↑', '→', '↓', '←'];
const SHARP = 3; // field samples along each side of a cell, so that cells show as blocks
type Point = [number, number];
type Cell = [number, number];

/** Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none). */
function distances(cells: string[], goal: Cell, cost: TracedGrid): number[][] {
  const rows = cells.length;
  const cols = cells[0].length;
  const dist = Array.from({ length: rows }, () => new Array<number>(cols).fill(-1));
  dist[goal[0]][goal[1]] = 0;
  cost.set(goal[0], goal[1], 0);
  const queue: Cell[] = [goal];
  let head = 0;
  while (head < queue.length) {
    const [r, c] = queue[head];
    head += 1;
    for (const [dr, dc] of STEPS) {
      const nr = r + dr;
      const nc = c + dc;
      if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr][nc] !== '#' && dist[nr][nc] < 0) {
        dist[nr][nc] = dist[r][c] + 1;
        cost.set(nr, nc, dist[nr][nc]);
        queue.push([nr, nc]);
      }
    }
  }
  return dist;
}

/** Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none). */
function flow(dist: number[][], cost: TracedGrid): number[][] {
  const rows = dist.length;
  const cols = dist[0].length;
  const arrow = Array.from({ length: rows }, () => new Array<number>(cols).fill(-1));
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (dist[r][c] <= 0) {
        continue; // a wall, an unreachable cell or the goal itself
      }
      for (const [k, [dr, dc]] of STEPS.entries()) { // the first neighbour one step nearer the goal
        const nr = r + dr;
        const nc = c + dc;
        if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && dist[nr][nc] === dist[r][c] - 1) {
          arrow[r][c] = k;
          break;
        }
      }
      cost.setText(r, c, ARROWS[arrow[r][c]]);
    }
  }
  return arrow;
}

/** A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
 * The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell. */
function aStar(cells: string[], start: Cell, goal: Cell): number {
  const rows = cells.length;
  const cols = cells[0].length;
  const g = Array.from({ length: rows }, () => new Array<number>(cols).fill(-1));
  const closed = Array.from({ length: rows }, () => new Array<boolean>(cols).fill(false));
  g[start[0]][start[1]] = 0;
  const frontier: Cell[] = [start];
  let expanded = 0;
  while (frontier.length > 0) {
    let pick = 0;
    for (let i = 1; i < frontier.length; i++) {
      if (better(frontier[i], frontier[pick], g, goal)) {
        pick = i;
      }
    }
    const [r, c] = frontier.splice(pick, 1)[0];
    if (closed[r][c]) {
      continue;
    }
    closed[r][c] = true;
    expanded += 1;
    if (r === goal[0] && c === goal[1]) {
      break;
    }
    for (const [dr, dc] of STEPS) {
      const nr = r + dr;
      const nc = c + dc;
      if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr][nc] !== '#' && !closed[nr][nc]) {
        if (g[nr][nc] < 0 || g[r][c] + 1 < g[nr][nc]) {
          g[nr][nc] = g[r][c] + 1;
          frontier.push([nr, nc]);
        }
      }
    }
  }
  return expanded;
}

/** Whether open cell a goes before open cell b in A*. */
function better(a: Cell, b: Cell, g: number[][], goal: Cell): boolean {
  const ha = Math.abs(a[0] - goal[0]) + Math.abs(a[1] - goal[1]);
  const hb = Math.abs(b[0] - goal[0]) + Math.abs(b[1] - goal[1]);
  const fa = g[a[0]][a[1]] + ha;
  const fb = g[b[0]][b[1]] + hb;
  if (fa !== fb) {
    return fa < fb;
  }
  if (ha !== hb) {
    return ha < hb;
  }
  return a[0] < b[0] || (a[0] === b[0] && a[1] < b[1]);
}

/** Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b. */
function area2(a: Point, b: Point, c: Point): number {
  return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
}

function same(a: Point, b: Point): boolean {
  return a[0] === b[0] && a[1] === b[1];
}

/** The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
 * A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point. */
function portals(route: Cell[], rows: number): [Point, Point][] {
  const first: Point = [route[0][1], rows - 1 - route[0][0]];
  const edges: [Point, Point][] = [[first, first]];
  for (let k = 0; k + 1 < route.length; k++) {
    const [r, c] = route[k];
    const [nr, nc] = route[k + 1];
    const x = c;
    const y = rows - 1 - r;
    const dx = nc - c; // the step, with y pointing up
    const dy = r - nr;
    const mx = x + dx * 0.5; // the middle of the shared edge
    const my = y + dy * 0.5;
    // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
    edges.push([[mx - dy * 0.5, my + dx * 0.5], [mx + dy * 0.5, my - dx * 0.5]]);
  }
  const last: Point = [route[route.length - 1][1], rows - 1 - route[route.length - 1][0]];
  edges.push([last, last]);
  return edges;
}

/** The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
 * passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path. */
function funnel(gates: [Point, Point][], crowd: TracedPlane): Point[] {
  let apex = gates[0][0];
  let left = apex;
  let right = apex;
  let apexAt = 0;
  let leftAt = 0;
  let rightAt = 0;
  const corners: Point[] = [apex];
  crowd.path('taut path', corners, false, 'path');
  let i = 1;
  while (i < gates.length) {
    const [newLeft, newRight] = gates[i];
    if (area2(apex, right, newRight) >= 0.0) { // the right side can swing in (or stay)
      if (same(apex, right) || area2(apex, left, newRight) < 0.0) {
        right = newRight;
        rightAt = i;
      } else { // it would cross the left side: the left end is a corner
        turn(corners, left, crowd);
        apex = left;
        right = left;
        apexAt = leftAt;
        rightAt = leftAt;
        i = apexAt + 1;
        continue;
      }
    }
    if (area2(apex, left, newLeft) <= 0.0) { // the left side can swing in (or stay)
      if (same(apex, left) || area2(apex, right, newLeft) > 0.0) {
        left = newLeft;
        leftAt = i;
      } else { // it would cross the right side: the right end is a corner
        turn(corners, right, crowd);
        apex = right;
        left = right;
        apexAt = rightAt;
        leftAt = rightAt;
        i = apexAt + 1;
        continue;
      }
    }
    crowd.path('funnel', [left, apex, right], false, 'frontier');
    i += 1;
  }
  crowd.path('funnel', []);
  turn(corners, gates[gates.length - 1][0], crowd);
  return corners;
}

/** Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last. */
function turn(corners: Point[], p: Point, crowd: TracedPlane): void {
  if (same(p, corners[corners.length - 1])) {
    return;
  }
  if (corners.length >= 2 && area2(corners[corners.length - 2], corners[corners.length - 1], p) === 0.0) {
    corners[corners.length - 1] = p;
    crowd.path('taut path', corners, false, 'path');
  } else {
    corners.push(p);
    crowd.extend('taut path', p[0], p[1]);
  }
}

/** The length of a path, with square roots by Newton's method. */
function length(points: Point[]): number {
  let total = 0.0;
  for (let k = 0; k + 1 < points.length; k++) {
    const a = points[k];
    const b = points[k + 1];
    total += squareRoot((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
  }
  return total;
}

/** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let r = x > 1.0 ? x : 1.0;
  for (;;) {
    const nxt = 0.5 * (r + x / r);
    if (nxt >= r) {
      return r;
    }
    r = nxt;
  }
}

/** The number to one decimal place, written the same way in every language. */
function decimal(value: number): string {
  const tenths = Math.trunc(value * 10.0 + 0.5);
  return String(Math.floor(tenths / 10)) + '.' + String(tenths % 10);
}

export function run(input: { map: string[] }, t: Tracer): void {
  t.legend('target', 'Goal');
  t.legend('frontier', 'Funnel');
  t.legend('path', 'Taut path');
  t.legend('visited', 'Cells walked');
  t.legend('rejected', 'Wall');
  const cells = input.map;
  const rows = cells.length;
  const cols = cells[0].length;
  let goal: Cell = [-1, -1];
  search: for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (cells[r][c] === 'G') {
        goal = [r, c];
        break search;
      }
    }
  }
  const agents: [string, number, number][] = [];
  for (const name of 'ABCDEF') {
    for (let r = 0; r < rows; r++) {
      for (let c = 0; c < cols; c++) {
        if (cells[r][c] === name) {
          agents.push([name, r, c]);
        }
      }
    }
  }
  const cost = t.grid('cost', { cells });
  const crowd = t.plane('crowd', { x_min: -0.5, x_max: cols - 0.5, y_min: -0.5, y_max: rows - 0.5 });
  for (let r = 0; r < rows; r++) { // each run of wall cells along a row is one shaded rectangle
    let c = 0;
    while (c < cols) {
      if (cells[r][c] !== '#') {
        c += 1;
        continue;
      }
      let end = c;
      while (end + 1 < cols && cells[r][end + 1] === '#') {
        end += 1;
      }
      const y = rows - 1 - r;
      crowd.path(
        `wall ${r + 1}.${c + 1}`,
        [[c - 0.5, y - 0.5], [end + 0.5, y - 0.5], [end + 0.5, y + 0.5], [c - 0.5, y + 0.5]],
        false,
        'rejected',
        true,
      );
      c = end + 1;
    }
  }
  crowd.mark(crowd.add(goal[1], rows - 1 - goal[0], 'goal', 'diamond'), 'target');
  const dots = agents.map(([name, r, c]) => crowd.add(c, rows - 1 - r, name));
  cost.mark(goal[0], goal[1], 'target');

  t.note('One breadth-first search, outwards from the goal, gives every cell its distance to the goal');
  const dist = distances(cells, goal, cost);
  let searched = 0;
  for (const row of dist) {
    for (const d of row) {
      if (d >= 0) {
        searched += 1;
      }
    }
  }
  crowd.setField(
    SHARP * cols,
    SHARP * rows,
    (x, y) => dist[rows - 1 - Math.min(rows - 1, Math.trunc(y + 0.5))][Math.min(cols - 1, Math.trunc(x + 0.5))],
  );
  t.note('Each cell points to its nearest neighbour: the flow field');
  const arrow = flow(dist, cost);

  t.note('Every agent follows the arrow under it, all at once');
  const where: Cell[] = agents.map(([, r, c]) => [r, c]);
  const route: Cell[] = [where[0]];
  let moving = true;
  let tick = 0;
  while (moving) {
    moving = false;
    tick += 1;
    for (let k = 0; k < agents.length; k++) {
      const [r, c] = where[k];
      if (dist[r][c] > 0) {
        const [dr, dc] = STEPS[arrow[r][c]];
        where[k] = [r + dr, c + dc];
        crowd.move(dots[k], c + dc, rows - 1 - (r + dr));
        moving = true;
        if (k === 0) {
          route.push(where[k]);
        }
      }
    }
    t.set('tick', tick);
  }

  const chart = t.plot('cells searched', ['A* for each agent'], 'agents', 'cells', { steps: ['A* for each agent'] });
  chart.reference('one flow field', searched);
  let total = 0;
  chart.add('A* for each agent', 0, 0);
  for (const [k, [, r, c]] of agents.entries()) {
    total += aStar(cells, [r, c], goal);
    chart.add('A* for each agent', k + 1, total);
  }
  t.set('flow field cells', searched);
  t.set('A* cells', total);

  const name = agents[0][0];
  t.note(`Agent ${name} walked ${route.length - 1} steps along cell centres; pull that path tight`);
  crowd.path('cells walked', route.map(([r, c]) => [c, rows - 1 - r] as Point), false, 'visited');
  const corners = funnel(portals(route, rows), crowd);
  const bends = corners.length - 2;
  t.note(
    `Taut path: ${bends} ${bends === 1 ? 'corner' : 'corners'}, ${decimal(length(corners))} long ` +
      `instead of ${route.length - 1}`,
  );
}
