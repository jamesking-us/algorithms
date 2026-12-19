// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

const HEADINGS = ['up', 'right', 'down', 'left'];
const DR = [-1, 0, 1, 0]; // a step in each heading, in the same order
const DC = [0, 1, 0, -1];

function colour(black: boolean): string {
  return black ? 'done' : 'idle';
}

/** After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn. */
function catchUp(
  board: TracedGrid,
  t: Tracer,
  black: boolean[],
  shown: boolean[],
  shownAnt: number,
  ant: number,
  heading: number,
  step: number,
): number {
  for (let cell = 0; cell < board.size(); cell++) {
    if (cell !== ant && (black[cell] !== shown[cell] || cell === shownAnt)) {
      board.markCell(cell, colour(black[cell]));
      shown[cell] = black[cell];
    }
  }
  if (ant >= 0) {
    board.markCell(ant, 'active');
    t.set('heading', HEADINGS[heading]);
  }
  t.set('step', step);
  return ant;
}

/** Move the ant `steps` times, or until it walks off the board. Returns the number of steps taken.
 *
 * The first `detailedSteps` steps are shown one by one; after that the board is shown every
 * `showEvery` steps. */
function langtonsAnt(
  board: TracedGrid,
  t: Tracer,
  black: boolean[],
  r: number,
  c: number,
  heading: number,
  steps: number,
  detailedSteps: number,
  showEvery: number,
): number {
  const rows = board.rows();
  const cols = board.cols();
  board.mark(r, c, 'active');
  t.set('heading', HEADINGS[heading]);
  let shown = [...black]; // what is on screen, which lags behind while recording is paused
  let shownAnt = -1;
  let paused = false;
  let step = 0;
  while (step < steps) {
    if (step === detailedSteps) {
      t.note(`Skipping ahead: from here on the board is shown every ${showEvery} steps.`);
      t.pause();
      paused = true;
      shown = [...black];
      shownAnt = board.cell(r, c);
    }
    const cell = board.cell(r, c);
    if (black[cell]) {
      heading = (heading + 3) % 4; // on black, turn left
    } else {
      heading = (heading + 1) % 4; // on white, turn right
    }
    black[cell] = !black[cell]; // flip the cell
    board.mark(r, c, colour(black[cell]));
    r = r + DR[heading]; // and step forward
    c = c + DC[heading];
    step += 1;
    if (!(0 <= r && r < rows && 0 <= c && c < cols)) {
      break;
    }
    board.mark(r, c, 'active');
    t.set('heading', HEADINGS[heading]);
    t.set('step', step);
    if (paused && step % showEvery === 0 && step < steps) {
      t.resume();
      shownAnt = catchUp(board, t, black, shown, shownAnt, board.cell(r, c), heading, step);
      t.pause();
    }
  }
  const onBoard = 0 <= r && r < rows && 0 <= c && c < cols;
  if (paused) {
    t.resume();
    catchUp(board, t, black, shown, shownAnt, onBoard ? board.cell(r, c) : -1, heading, step);
  } else if (!onBoard) {
    t.set('step', step);
  }
  if (!onBoard) {
    t.note(`The ant has walked off the board after ${step} steps.`);
  }
  return step;
}

interface Input {
  board: GridSpec;
  ant: [number, number];
  heading: string;
  steps: number;
  detailed_steps: number;
  show_every: number;
}

export function run(input: Input, t: Tracer): void {
  const board = t.grid('board', input.board);
  const black = input.board.cells!.flatMap((line) => [...line].map((ch) => ch === 'B'));
  for (let cell = 0; cell < board.size(); cell++) {
    if (black[cell]) {
      board.markCell(cell, 'done');
    }
  }
  const [r, c] = input.ant;
  langtonsAnt(
    board,
    t,
    black,
    r,
    c,
    HEADINGS.indexOf(input.heading),
    input.steps,
    input.detailed_steps,
    input.show_every,
  );
}
