// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
import { Prng, type TracedArray, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** A player's cumulative regrets and the sum of the strategies it has played. */
class Learner {
  readonly regrets: number[];
  readonly strategySum: number[];

  constructor(actions: number) {
    this.regrets = new Array<number>(actions).fill(0);
    this.strategySum = new Array<number>(actions).fill(0.0);
  }

  /** Each action in proportion to its positive regret; uniform when no regret is positive. */
  strategy(): number[] {
    let positive = 0;
    for (const r of this.regrets) {
      if (r > 0) {
        positive += r;
      }
    }
    if (positive === 0) {
      return new Array<number>(this.regrets.length).fill(1.0 / this.regrets.length);
    }
    return this.regrets.map((r) => (r > 0 ? r : 0) / positive);
  }

  /** Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret. */
  choose(prng: Prng): number {
    let positive = 0;
    for (const r of this.regrets) {
      if (r > 0) {
        positive += r;
      }
    }
    if (positive === 0) {
      return prng.nextInt(this.regrets.length);
    }
    let ticket = prng.nextInt(positive);
    for (let a = 0; a < this.regrets.length; a++) {
      if (this.regrets[a] > 0) {
        if (ticket < this.regrets[a]) {
          return a;
        }
        ticket -= this.regrets[a];
      }
    }
    return this.regrets.length - 1;
  }

  average(rounds: number): number[] {
    return this.strategySum.map((s) => s / rounds);
  }
}

/** An action drawn with probability proportional to its weight. */
function fixedChoice(prng: Prng, weights: number[]): number {
  let total = 0;
  for (const w of weights) {
    total += w;
  }
  let ticket = prng.nextInt(total);
  for (let a = 0; a < weights.length; a++) {
    if (ticket < weights[a]) {
      return a;
    }
    ticket -= weights[a];
  }
  return weights.length - 1;
}

/** The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column
 * (the second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty list if the
 * system is singular or the answer has a negative entry. */
function equilibrium(payoff: number[][]): number[] {
  const n = payoff.length;
  const rows: number[][] = [];
  for (let j = 0; j < n; j++) {
    const row: number[] = [];
    for (let i = 0; i < n; i++) {
      row.push(payoff[i][j]);
    }
    row.push(-1.0, 0.0);
    rows.push(row);
  }
  rows.push([...new Array<number>(n).fill(1.0), 0.0, 1.0]);
  const size = n + 1;
  for (let col = 0; col < size; col++) {
    let pivot = col;
    for (let r = col + 1; r < size; r++) {
      if (Math.abs(rows[r][col]) > Math.abs(rows[pivot][col])) {
        pivot = r;
      }
    }
    if (Math.abs(rows[pivot][col]) < 1e-12) {
      return [];
    }
    [rows[col], rows[pivot]] = [rows[pivot], rows[col]];
    for (let r = 0; r < size; r++) {
      if (r !== col) {
        const factor = rows[r][col] / rows[col][col];
        for (let c = col; c <= size; c++) {
          rows[r][c] -= factor * rows[col][c];
        }
      }
    }
  }
  const x: number[] = [];
  for (let i = 0; i < n; i++) {
    x.push(rows[i][size] / rows[i][i]);
  }
  for (const p of x) {
    if (p < -1e-9) {
      return [];
    }
  }
  return x;
}

function percent(p: number): number {
  return Math.trunc(p * 100.0 + 0.5);
}

/** What is on screen: each learner's regrets, the strategies table and the first player's average strategy. */
class Board {
  readonly t: Tracer;
  readonly names: string[];
  readonly bars: TracedArray[] = [];
  readonly table: TracedGrid;
  readonly chart: TracedPlot;

  constructor(t: Tracer, names: string[], learners: number) {
    this.t = t;
    this.names = names;
    for (let p = 0; p < learners; p++) {
      this.bars.push(t.labelledArray(`player ${p + 1} regrets`, new Array<number>(names.length).fill(0), names));
    }
    this.table = t.table('strategies', ['P1 now', 'P1 average', 'P2 now', 'P2 average'], names);
    this.chart = t.plot('player 1 strategy', [...names.map((n) => `${n} average`), `${names[0]} now`], 'round', 'probability', {
      yRange: [0, 1],
    });
  }

  show(players: Learner[], fixed: number[], rounds: number): void {
    this.t.set('round', rounds);
    for (let p = 0; p < this.bars.length; p++) {
      for (let a = 0; a < this.names.length; a++) {
        this.bars[p].set(a, players[p].regrets[a]);
      }
    }
    for (let p = 0; p < 2; p++) {
      const now = p < players.length ? players[p].strategy() : fixed;
      const average = p < players.length ? players[p].average(rounds) : fixed;
      for (let a = 0; a < this.names.length; a++) {
        this.table.set(2 * p, a, percent(now[a]));
        this.table.set(2 * p + 1, a, percent(average[a]));
      }
    }
    this.plot(players, rounds);
  }

  /** Add player 1's average strategy and its current chance of rock to the chart. */
  plot(players: Learner[], rounds: number): void {
    const average = players[0].average(rounds);
    for (let a = 0; a < this.names.length; a++) {
      this.chart.add(`${this.names[a]} average`, rounds, average[a]);
    }
    this.chart.add(`${this.names[0]} now`, rounds, players[0].strategy()[0]);
  }
}

interface Input {
  seed: number;
  actions: string[];
  payoff: number[][];
  opponent: number[] | null;
  rounds: number;
  detail: number;
  every: number;
  board_every: number;
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const names = input.actions;
  const payoff = input.payoff; // payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
  const n = names.length;
  const weights = input.opponent ?? null; // null: player 2 learns too; otherwise its fixed mix of actions
  const learners = weights === null ? 2 : 1;
  let fixed: number[] = [];
  if (weights !== null) {
    let total = 0;
    for (const w of weights) {
      total += w;
    }
    fixed = weights.map((w) => w / total);
  }
  const players: Learner[] = [];
  for (let p = 0; p < learners; p++) {
    players.push(new Learner(n));
  }
  const board = new Board(t, names, learners);
  t.legend('done', 'Best reply');
  t.legend('target', 'Played this round');

  if (learners === 2) {
    const target = equilibrium(payoff);
    let same = true;
    for (let a = 1; a < target.length; a++) {
      if (Math.abs(target[a] - target[0]) > 1e-9) {
        same = false;
      }
    }
    if (target.length > 0 && same) {
      board.chart.reference('equilibrium, every action', target[0]);
    } else {
      for (let a = 0; a < target.length; a++) {
        board.chart.reference(`${names[a]} at equilibrium`, target[a]);
      }
    }
    t.note('Both players start with no regrets and play uniformly at random');
  } else {
    const mix = names.map((name, a) => `${name} ${percent(fixed[a])}%`).join(', ');
    t.note(`Player 2 does not learn: it always plays ${mix}`);
  }

  const rounds = input.rounds;
  const detail = input.detail;
  const every = input.every;
  const boardEvery = input.board_every;
  for (let r = 1; r <= rounds; r++) {
    const strategies = players.map((player) => player.strategy());
    const first = players[0].choose(prng);
    const second = weights === null ? players[1].choose(prng) : fixedChoice(prng, weights);
    // Regret of each action: what it would have won against what the other player did, minus what was won.
    for (let a = 0; a < n; a++) {
      players[0].regrets[a] += payoff[a][second] - payoff[first][second];
    }
    if (learners === 2) {
      for (let b = 0; b < n; b++) {
        players[1].regrets[b] += payoff[first][second] - payoff[first][b];
      }
    }
    for (let p = 0; p < learners; p++) {
      for (let a = 0; a < n; a++) {
        players[p].strategySum[a] += strategies[p][a];
      }
    }
    if (r <= detail) {
      t.note(`Round ${r}: player 1 plays ${names[first]}, player 2 plays ${names[second]}; player 1 wins ${payoff[first][second]}`);
      board.table.mark(0, first, 'target');
      board.table.mark(2, second, 'target');
      board.show(players, fixed, r);
      board.table.mark(0, first, 'idle');
      board.table.mark(2, second, 'idle');
    } else if (r % boardEvery === 0 || r === rounds) {
      board.show(players, fixed, r);
    } else if (r % every === 0) {
      board.plot(players, r);
    }
    if (r === detail) {
      t.note(`From here on the chart gets a point every ${every} rounds, and the regrets and table are shown every ${boardEvery}`);
    }
  }

  const average = players[0].average(rounds);
  if (learners === 1) {
    let best = 0;
    let bestValue = 0.0;
    for (let a = 0; a < n; a++) {
      let value = 0.0;
      for (let b = 0; b < n; b++) {
        value += fixed[b] * payoff[a][b];
      }
      if (a === 0 || value > bestValue) {
        best = a;
        bestValue = value;
      }
    }
    board.table.mark(1, best, 'done');
    t.note(
      `Against this fixed mix the best reply is ${names[best]}; regret matching plays it ${percent(average[best])}% of the time on average, and the regrets of the other actions keep falling`,
    );
  } else {
    const shares = names.map((name, a) => `${name} ${percent(average[a])}%`).join(', ');
    const balance = equilibrium(payoff);
    let gap = 0;
    for (let a = 0; a < balance.length; a++) {
      const off = percent(average[a]) - percent(balance[a]);
      gap = Math.max(gap, off >= 0 ? off : -off);
    }
    if (balance.length > 0 && gap <= 5) {
      const aim = names.map((name, a) => `${name} ${percent(balance[a])}%`).join(', ');
      t.note(
        `After ${rounds} rounds player 1's average strategy is ${shares}; the equilibrium is ${aim}. The strategy of the moment still swings from one action to another`,
      );
    } else {
      t.note(`After ${rounds} rounds player 1's average strategy is ${shares}; the strategy of the moment still swings from one action to another`);
    }
  }
}
