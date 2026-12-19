// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
// the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

/** The rooms above, right of, below and left of this one: two cells away, inside the border. */
function roomsNextTo(maze: TracedGrid, room: number): number[] {
  const r = maze.row(room);
  const c = maze.col(room);
  const steps = [
    [r - 2, c],
    [r, c + 2],
    [r + 2, c],
    [r, c - 2],
  ];
  return steps
    .filter(([nr, nc]) => 0 < nr && nr < maze.rows() - 1 && 0 < nc && nc < maze.cols() - 1)
    .map(([nr, nc]) => maze.cell(nr, nc));
}

/** The cell halfway between two neighbouring rooms. */
function wallBetween(a: number, b: number): number {
  return Math.floor((a + b) / 2);
}

/**
 * Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
 *
 * Returns, for every cell, whether it has been carved open.
 */
function carveByBacktracking(maze: TracedGrid, t: Tracer, prng: Prng): boolean[] {
  const openCell = new Array<boolean>(maze.size()).fill(false);
  const stack = t.stack('stack', 'maze');
  const start = maze.cell(1, 1);
  openCell[start] = true;
  maze.markCell(start, 'frontier');
  stack.push(start);

  while (!stack.empty()) {
    const room = stack.top();
    const unvisited = roomsNextTo(maze, room).filter((other) => !openCell[other]);
    if (unvisited.length > 0) {
      const other = unvisited[prng.nextInt(unvisited.length)];
      const wall = wallBetween(room, other);
      openCell[wall] = true;
      maze.markCell(wall, 'frontier');
      openCell[other] = true;
      maze.markCell(other, 'frontier');
      stack.push(other);
    } else {
      stack.pop(); // a dead end: nothing new to reach from here
      maze.markCell(room, 'visited');
      if (!stack.empty()) {
        maze.markCell(wallBetween(room, stack.top()), 'visited');
      }
    }
  }
  return openCell;
}

/** Prim: take a room into the maze, and note each wall that now separates the maze from rock. */
function addRoom(maze: TracedGrid, room: number, openCell: boolean[], candidates: [number, number][]): void {
  openCell[room] = true;
  maze.markCell(room, 'visited');
  for (const other of roomsNextTo(maze, room)) {
    if (!openCell[other]) {
      const wall = wallBetween(room, other);
      maze.markCell(wall, 'frontier');
      candidates.push([wall, other]);
    }
  }
}

/**
 * Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
 *
 * Returns, for every cell, whether it has been carved open.
 */
function carveByPrim(maze: TracedGrid, prng: Prng): boolean[] {
  const openCell = new Array<boolean>(maze.size()).fill(false);
  const candidates: [number, number][] = []; // [wall, the room behind it], for every wall on the edge of the maze

  addRoom(maze, maze.cell(1, 1), openCell, candidates);
  while (candidates.length > 0) {
    const k = prng.nextInt(candidates.length);
    const [wall, room] = candidates[k];
    candidates[k] = candidates[candidates.length - 1]; // remove entry k: move the last one into its place
    candidates.pop();
    if (openCell[room]) {
      maze.markCell(wall, 'rejected'); // the room behind it has joined since: opening this would make a loop
    } else {
      openCell[wall] = true;
      maze.markCell(wall, 'visited');
      addRoom(maze, room, openCell, candidates);
    }
  }
  return openCell;
}

/** Rooms with exactly one way out. */
function countDeadEnds(maze: TracedGrid, openCell: boolean[]): number {
  let deadEnds = 0;
  for (let r = 1; r < maze.rows() - 1; r += 2) {
    for (let c = 1; c < maze.cols() - 1; c += 2) {
      const exits = [
        openCell[maze.cell(r - 1, c)],
        openCell[maze.cell(r, c + 1)],
        openCell[maze.cell(r + 1, c)],
        openCell[maze.cell(r, c - 1)],
      ];
      if (exits.filter((exit) => exit).length === 1) {
        deadEnds += 1;
      }
    }
  }
  return deadEnds;
}

export function run(input: { grid: GridSpec; seed: number; algorithm: string }, t: Tracer): void {
  const maze = t.grid('maze', input.grid);
  const prng = new Prng(input.seed);
  let openCell: boolean[];
  if (input.algorithm === 'prim') {
    openCell = carveByPrim(maze, prng);
  } else {
    openCell = carveByBacktracking(maze, t, prng);
  }
  const rooms = Math.floor(maze.rows() / 2) * Math.floor(maze.cols() / 2);
  t.set('rooms', rooms);
  t.set('walls opened', openCell.filter((open) => open).length - rooms);
  t.set('dead ends', countDeadEnds(maze, openCell));
}
