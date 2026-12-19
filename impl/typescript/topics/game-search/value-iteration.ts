// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers. */
function hundredths(value: number): number {
  if (value < 0) {
    return -Math.trunc(-value * 100.0 + 0.5);
  }
  return Math.trunc(value * 100.0 + 0.5);
}

/** Apply the Bellman update once to every cell, in place. Returns the largest change it made. */
function sweep(
  world: TracedGrid, values: number[], goal: number, pit: number, stepReward: number, discount: number,
): number {
  let largest = 0.0;
  for (let cell = 0; cell < world.size(); cell++) {
    if (cell === goal || cell === pit || world.isWall(world.row(cell), world.col(cell))) {
      continue; // the values of the two exits are given, and a wall has none
    }
    world.markCell(cell, 'active');
    let moves = 0;
    let best = 0.0;
    for (const neighbour of world.neighbors(cell)) {
      // A move earns the step reward now and the neighbour's value, discounted, from then on.
      const worth = stepReward + discount * values[neighbour];
      if (moves === 0 || worth > best) {
        best = worth;
      }
      moves += 1;
    }
    if (moves > 0) {
      let change = best - values[cell];
      if (change < 0) {
        change = -change;
      }
      largest = Math.max(largest, change);
      values[cell] = best;
      world.setCell(cell, hundredths(best));
    }
    world.markCell(cell, 'idle');
  }
  return largest;
}

/**
 * Return the value of every cell: the best total of discounted rewards that can be collected from it.
 *
 * Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
 * always succeed. The first sweep is shown cell by cell, later ones only by their results.
 */
export function valueIteration(
  world: TracedGrid,
  goal: number,
  pit: number,
  stepReward: number,
  discount: number,
  tolerance: number,
  maxSweeps: number,
  t: Tracer,
): number[] {
  const chart = t.plot('change', ['largest change'], 'sweep', 'largest change');
  const values = new Array<number>(world.size()).fill(0.0);
  values[goal] = 1.0;
  world.setCell(goal, 100);
  world.markCell(goal, 'target');
  values[pit] = -1.0;
  world.setCell(pit, -100);
  world.markCell(pit, 'rejected');

  let sweeps = 0;
  while (true) {
    const before = [...values];
    const change = sweep(world, values, goal, pit, stepReward, discount);
    sweeps += 1;
    if (sweeps > 1) {
      t.resume();
      for (let cell = 0; cell < world.size(); cell++) {
        if (hundredths(values[cell]) !== hundredths(before[cell])) {
          world.setCell(cell, hundredths(values[cell])); // what the sweep changed, unrecorded
        }
      }
    }
    t.set('sweep', sweeps);
    chart.add('largest change', sweeps, change);
    if (change < tolerance) {
      t.note(
        `The largest change is below the tolerance: the values have settled after ${sweeps} sweeps`,
      );
      break;
    }
    if (sweeps === maxSweeps) {
      t.note(`Stopped at the limit of ${maxSweeps} sweeps: the values were still changing`);
      break;
    }
    if (sweeps === 1) {
      t.note(
        'Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown',
      );
    }
    t.pause(); // the next sweep runs, but its steps are not recorded
  }
  return values;
}

/** Follow the best move from the start until the game ends. Returns the cells passed through. */
function greedyPath(
  world: TracedGrid, values: number[], start: number, goal: number, pit: number, t: Tracer,
): number[] {
  const path = [start];
  const onPath = new Array<boolean>(world.size()).fill(false);
  let cell = start;
  while (cell !== goal && cell !== pit) {
    onPath[cell] = true;
    world.markCell(cell, 'path');
    let best = -1;
    for (const neighbour of world.neighbors(cell)) {
      // Every move earns the same step reward, so the best move is to the most valuable neighbour.
      if (best === -1 || values[neighbour] > values[best]) {
        best = neighbour;
      }
    }
    if (best === -1 || onPath[best]) {
      t.note(
        'The best moves from the start go round in a circle: nothing makes an exit better than wandering',
      );
      return path;
    }
    cell = best;
    path.push(cell);
  }
  if (cell === goal) {
    t.note(`The best moves from the start reach the goal in ${path.length - 1} steps`);
  } else {
    t.note(
      `The best moves from the start end in the pit after ${path.length - 1} steps: every other way costs more`,
    );
  }
  return path;
}

interface Input {
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  pit: [number, number];
  step_reward: number;
  discount: number;
  tolerance: number;
  max_sweeps: number;
}

export function run(input: Input, t: Tracer): void {
  const world = t.grid('world', input.world);
  const start = world.cell(...input.start);
  const goal = world.cell(...input.goal);
  const pit = world.cell(...input.pit);
  const values = valueIteration(
    world, goal, pit, input.step_reward, input.discount, input.tolerance, input.max_sweeps, t,
  );
  greedyPath(world, values, start, goal, pit, t);
}
