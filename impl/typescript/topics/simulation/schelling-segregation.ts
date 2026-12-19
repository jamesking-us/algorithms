// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const EMPTY = 0;
const AROUND: [number, number][] = [[-1, -1], [-1, 0], [-1, 1], [0, -1], [0, 1], [1, -1], [1, 0], [1, 1]];

/** The mark of each group. */
function state(group: number): string {
  return group === 1 ? 'visited' : 'active';
}

/** How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied. */
function neighbours(town: number[][], r: number, c: number): [number, number] {
  const n = town.length;
  let same = 0;
  let occupied = 0;
  for (const [dr, dc] of AROUND) {
    const nr = r + dr;
    const nc = c + dc;
    if (0 <= nr && nr < n && 0 <= nc && nc < n && town[nr][nc] !== EMPTY) {
      occupied++;
      if (town[nr][nc] === town[r][c]) {
        same++;
      }
    }
  }
  return [same, occupied];
}

/** At least `similar` percent of the agent's neighbours are like it (in whole numbers: no rounding). */
function content(town: number[][], r: number, c: number, similar: number): boolean {
  const [same, occupied] = neighbours(town, r, c);
  return same * 100 >= similar * occupied;
}

/** The percentage of all agents' neighbours that belong to the agent's own group. */
function similarity(town: number[][]): number {
  const n = town.length;
  let sameTotal = 0;
  let occupiedTotal = 0;
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (town[r][c] !== EMPTY) {
        const [same, occupied] = neighbours(town, r, c);
        sameTotal += same;
        occupiedTotal += occupied;
      }
    }
  }
  return occupiedTotal > 0 ? (100.0 * sameTotal) / occupiedTotal : 100.0;
}

/** Visit the agents in reading order, as they stood when the round began; move each one that is not content to
 * a random empty cell. Returns the number of moves. */
function oneRound(grid: TracedGrid, town: number[][], similar: number, prng: Prng): number {
  const n = town.length;
  const agents: [number, number][] = [];
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (town[r][c] !== EMPTY) {
        agents.push([r, c]);
      }
    }
  }
  let moves = 0;
  for (const [r, c] of agents) {
    if (content(town, r, c, similar)) {
      continue;
    }
    const empties: [number, number][] = [];
    for (let er = 0; er < n; er++) {
      for (let ec = 0; ec < n; ec++) {
        if (town[er][ec] === EMPTY) {
          empties.push([er, ec]);
        }
      }
    }
    const [er, ec] = empties[prng.nextInt(empties.length)];
    const group = town[r][c];
    grid.mark(r, c, 'target');
    town[er][ec] = group;
    town[r][c] = EMPTY;
    grid.mark(r, c, 'idle');
    grid.mark(er, ec, state(group));
    moves++;
  }
  return moves;
}

/** Run rounds until nobody moves or `rounds` have passed. Returns the number of rounds that had moves. */
function schelling(
  grid: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  town: number[][],
  similar: number,
  rounds: number,
  prng: Prng,
): number {
  let agents = 0;
  for (const row of town) {
    for (const cell of row) {
      if (cell !== EMPTY) {
        agents++;
      }
    }
  }
  chart.add('similar neighbours', 0, similarity(town));
  for (let number = 1; number <= rounds; number++) {
    t.set('round', number);
    const moves = oneRound(grid, town, similar, prng);
    chart.add('similar neighbours', number, similarity(town));
    chart.add('agents moving', number, agents > 0 ? (100.0 * moves) / agents : 0.0);
    if (moves === 0) {
      t.note('Every agent is content: nobody moves any more.');
      return number - 1;
    }
  }
  return rounds;
}

interface Input {
  size: number;
  blue: number;
  orange: number;
  similar: number;
  rounds: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Blue group');
  t.legend('active', 'Orange group');
  t.legend('target', 'Not content: moving');
  const n = input.size;
  const prng = new Prng(input.seed);
  const cells = [
    ...new Array<number>(input.blue).fill(1),
    ...new Array<number>(input.orange).fill(2),
    ...new Array<number>(Math.max(n * n - input.blue - input.orange, 0)).fill(EMPTY),
  ];
  prng.shuffle(cells);
  const town = Array.from({ length: n }, (_, r) => cells.slice(r * n, (r + 1) * n));
  const grid = t.grid('town', { cells: new Array<string>(n).fill('.'.repeat(n)) });
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (town[r][c] !== EMPTY) {
        grid.mark(r, c, state(town[r][c]));
      }
    }
  }
  const chart = t.plot('segregation', ['similar neighbours', 'agents moving'], 'round', 'percent');
  t.set('wants alike (%)', input.similar);
  schelling(grid, chart, t, town, input.similar, input.rounds, prng);
}
