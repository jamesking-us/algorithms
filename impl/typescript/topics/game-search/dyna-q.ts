// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order of the model table's columns
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];

/** The true world: open cells and walls, some of which can change. A move into a wall or off the grid
 * leaves the agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0. */
class Maze {
  readonly grid: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly closed: boolean[]; // walls that are not walls of the grid itself and may open

  constructor(grid: TracedGrid, start: number, goal: number, closed: number[]) {
    this.grid = grid;
    this.start = start;
    this.goal = goal;
    this.closed = new Array<boolean>(grid.size()).fill(false);
    for (const cell of closed) {
      this.closed[cell] = true;
    }
  }

  blocked(r: number, c: number): boolean {
    if (r < 0 || r >= this.grid.rows() || c < 0 || c >= this.grid.cols()) {
      return true;
    }
    return this.grid.isWall(r, c) || this.closed[this.grid.cell(r, c)];
  }

  step(cell: number, move: number): [number, number] {
    const r = this.grid.row(cell) + ROW_STEP[move];
    const c = this.grid.col(cell) + COL_STEP[move];
    const after = this.blocked(r, c) ? cell : this.grid.cell(r, c);
    return [after === this.goal ? 1.0 : 0.0, after];
  }

  /** The fewest moves from the start to the goal, by breadth-first search. */
  shortest(): number {
    const distance = new Array<number>(this.grid.size()).fill(-1);
    distance[this.start] = 0;
    const frontier = [this.start];
    let head = 0;
    while (head < frontier.length) {
      const cell = frontier[head];
      head += 1;
      for (let move = 0; move < 4; move++) {
        const [, after] = this.step(cell, move);
        if (distance[after] === -1) {
          distance[after] = distance[cell] + 1;
          frontier.push(after);
        }
      }
    }
    return distance[this.goal];
  }
}

/** Q values for every move in every cell, a model of the moves made so far, and its own random numbers. */
class Agent {
  readonly maze: Maze;
  readonly planning: number;
  readonly alpha: number;
  readonly gamma: number;
  readonly epsilon: number;
  readonly prng: Prng;
  readonly q: number[][] = [];
  readonly model: ([number, number] | null)[][] = [];
  readonly seen: [number, number][] = []; // the moves in the model, in the order they were first made

  constructor(maze: Maze, planning: number, alpha: number, gamma: number, epsilon: number, prng: Prng) {
    this.maze = maze;
    this.planning = planning;
    this.alpha = alpha;
    this.gamma = gamma;
    this.epsilon = epsilon;
    this.prng = prng;
    const size = maze.grid.size();
    for (let cell = 0; cell < size; cell++) {
      this.q.push([0.0, 0.0, 0.0, 0.0]);
      this.model.push([null, null, null, null]);
    }
  }

  /** The moves with the highest Q value in a cell. */
  greedy(cell: number): number[] {
    let best = this.q[cell][0];
    for (let move = 1; move < 4; move++) {
      best = Math.max(best, this.q[cell][move]);
    }
    const moves: number[] = [];
    for (let move = 0; move < 4; move++) {
      if (this.q[cell][move] === best) {
        moves.push(move);
      }
    }
    return moves;
  }

  /** Epsilon-greedy: usually a best move (ties broken at random), sometimes any move. */
  choose(cell: number): number {
    if (this.prng.nextDouble() < this.epsilon) {
      return this.prng.nextInt(4);
    }
    const best = this.greedy(cell);
    return best.length === 1 ? best[0] : best[this.prng.nextInt(best.length)];
  }

  /** The Q-learning update towards the reward plus the discounted value of the best next move. */
  update(cell: number, move: number, reward: number, after: number): void {
    let future = 0.0;
    if (after !== this.maze.goal) {
      future = this.q[after][0];
      for (let m = 1; m < 4; m++) {
        future = Math.max(future, this.q[after][m]);
      }
    }
    this.q[cell][move] += this.alpha * (reward + this.gamma * future - this.q[cell][move]);
  }

  /** One real episode from the start, with planning after every move. Returns the number of moves. */
  episode(maxSteps: number): number {
    let cell = this.maze.start;
    let steps = 0;
    while (cell !== this.maze.goal && steps < maxSteps) {
      const move = this.choose(cell);
      const [reward, after] = this.maze.step(cell, move);
      this.update(cell, move, reward, after);
      if (this.model[cell][move] === null) {
        this.seen.push([cell, move]);
      }
      this.model[cell][move] = [reward, after];
      for (let i = 0; i < this.planning; i++) {
        const [was, made] = this.seen[this.prng.nextInt(this.seen.length)];
        const [imaginedReward, imaginedAfter] = this.model[was][made]!;
        this.update(was, made, imaginedReward, imaginedAfter);
      }
      cell = after;
      steps += 1;
    }
    return steps;
  }
}

/** Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that
 * gains a row for each cell the agent has moved from. */
class View {
  readonly agent: Agent;
  readonly grid: TracedGrid;
  readonly arrows: string[];
  readonly rows: number[];
  readonly known: number[][] = []; // the destination each model cell shows
  readonly table: TracedGrid | null;

  constructor(t: Tracer, agent: Agent, showModel: boolean) {
    this.agent = agent;
    this.grid = agent.maze.grid;
    this.arrows = new Array<string>(this.grid.size()).fill('');
    this.rows = new Array<number>(this.grid.size()).fill(-1);
    for (let cell = 0; cell < this.grid.size(); cell++) {
      this.known.push([-2, -2, -2, -2]);
    }
    this.table = showModel ? t.table('model', [], ARROWS) : null;
  }

  name(cell: number): string {
    return `${this.grid.row(cell)},${this.grid.col(cell)}`;
  }

  show(): void {
    const agent = this.agent;
    for (let cell = 0; cell < this.grid.size(); cell++) {
      if (cell === agent.maze.goal || this.grid.isWall(this.grid.row(cell), this.grid.col(cell))) {
        continue;
      }
      const best = agent.greedy(cell);
      const arrow = agent.q[cell][best[0]] > 0.0 ? ARROWS[best[0]] : '';
      if (arrow !== this.arrows[cell]) {
        this.arrows[cell] = arrow;
        if (arrow === '') {
          this.grid.clear(this.grid.row(cell), this.grid.col(cell));
        } else {
          this.grid.setText(this.grid.row(cell), this.grid.col(cell), arrow);
        }
      }
    }
    if (this.table === null) {
      return;
    }
    for (const [cell, move] of agent.seen) {
      const after = agent.model[cell][move]![1];
      if (this.rows[cell] === -1) {
        this.rows[cell] = this.table.addRow(this.name(cell));
      }
      if (this.known[cell][move] !== after) {
        if (this.known[cell][move] !== -2) {
          this.table.mark(this.rows[cell], move, 'rejected');
        }
        this.known[cell][move] = after;
        this.table.setText(this.rows[cell], move, after === cell ? 'stays' : this.name(after));
      }
    }
  }
}

interface Change {
  episode: number;
  close: [number, number][];
  open: [number, number][];
}

interface Input {
  maze: GridSpec;
  start: [number, number];
  goal: [number, number];
  closed: [number, number][];
  planning: number[];
  alpha: number;
  gamma: number;
  epsilon: number;
  seed: number;
  shown: number;
  change?: Change | null;
  episodes: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Goal');
  t.legend('active', 'Start');
  t.legend('rejected', 'Wall that moves / corrected by experience');
  const grid = t.grid('maze', input.maze);
  const start = grid.cell(input.start[0], input.start[1]);
  const goal = grid.cell(input.goal[0], input.goal[1]);
  const closed = input.closed.map(([r, c]) => grid.cell(r, c));
  const maze = new Maze(grid, start, goal, closed);
  grid.markCell(start, 'active');
  grid.markCell(goal, 'target');
  for (const cell of closed) {
    grid.markCell(cell, 'rejected');
  }
  const plans = input.planning;
  const agents = plans.map((n) => new Agent(maze, n, input.alpha, input.gamma, input.epsilon, new Prng(input.seed)));
  const shown = input.shown;
  const view = new View(t, agents[shown], plans[shown] > 0);
  const names = plans.map((n) => `n = ${n}`);
  const chart = t.plot('steps per episode', names, 'episode', 'moves', { logY: true });
  chart.reference('shortest', maze.shortest());
  t.set('planning n', plans[shown]);
  const change = input.change ?? null;
  for (let episode = 1; episode <= input.episodes; episode++) {
    if (change !== null && episode === change.episode) {
      for (const [r, c] of change.close) {
        maze.closed[grid.cell(r, c)] = true;
        grid.mark(r, c, 'rejected');
      }
      for (const [r, c] of change.open) {
        maze.closed[grid.cell(r, c)] = false;
        grid.mark(r, c, 'idle');
      }
      chart.reference('shortest', maze.shortest());
      t.note("The maze changes. The agents' models still describe the old maze until real moves correct them");
    }
    t.set('episode', episode);
    for (let a = 0; a < agents.length; a++) {
      const steps = agents[a].episode(input.max_steps);
      chart.add(names[a], episode, steps);
    }
    view.show();
  }
  for (let a = 0; a < agents.length; a++) {
    let cell = start;
    const visited = new Array<boolean>(grid.size()).fill(false);
    let moves = 0;
    while (cell !== goal && !visited[cell]) {
      visited[cell] = true;
      cell = maze.step(cell, agents[a].greedy(cell)[0])[1];
      moves += 1;
    }
    const result = cell === goal ? `reach the goal in ${moves} moves` : 'never reach the goal';
    t.note(`${names[a]}: following its best moves from the start, it would ${result}`);
  }
}
