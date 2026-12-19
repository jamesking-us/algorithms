// Flood fill: paint every cell that can be reached from a start cell, by recursion.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Return the cells reachable from start, in the order they were painted. */
export function floodFill(grid: TracedGrid, t: Tracer, start: number): number[] {
  const painted = new Array<boolean>(grid.size()).fill(false);
  const order: number[] = [];
  fill(grid, t, start, 1, painted, order);
  t.set('painted', order.length);
  return order;
}

/** Paint this cell, then every unpainted cell that can be reached through it. */
function fill(grid: TracedGrid, t: Tracer, cell: number, depth: number, painted: boolean[], order: number[]): void {
  t.enter('fill', { r: grid.row(cell), c: grid.col(cell) });
  painted[cell] = true;
  order.push(cell);
  grid.setCell(cell, depth); // how many calls are open, this one included
  grid.markCell(cell, 'active');
  for (const neighbor of grid.neighbors(cell)) {
    if (!painted[neighbor]) {
      fill(grid, t, neighbor, depth + 1, painted, order);
    }
  }
  grid.markCell(cell, 'done');
  t.exit();
}

export function run(input: { grid: GridSpec; start: [number, number] }, t: Tracer): void {
  const grid = t.grid('grid', input.grid);
  floodFill(grid, t, grid.cell(input.start[0], input.start[1]));
}
