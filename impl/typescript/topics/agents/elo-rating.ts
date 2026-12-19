// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
import { fmath, Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const START = 1500.0; // everyone's first rating
const LN10 = 2.302585092994046;
const RATING = 0; // the columns of the table
const WINS = 1;
const LOSSES = 2;

/** The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)). */
function expectedScore(rating: number, opponent: number): number {
  return 1.0 / (1.0 + fmath.exp(((opponent - rating) / 400.0) * LN10));
}

/** A stand-in for a judge comparing two answers: pick two models at random and let the first win
 * with the chance its hidden strength gives it. Return [winner, loser] pairs. */
function drawnGames(strengths: number[], count: number, prng: Prng): number[][] {
  const games: number[][] = [];
  for (let g = 0; g < count; g++) {
    const first = prng.nextInt(strengths.length);
    let second = prng.nextInt(strengths.length - 1);
    if (second >= first) {
      second += 1;
    }
    const chance = expectedScore(strengths[first], strengths[second]);
    if (prng.nextDouble() < chance) {
      games.push([first, second]);
    } else {
      games.push([second, first]);
    }
  }
  return games;
}

/** Update the ratings after each [winner, loser] game in turn and return the final ratings. */
function rate(names: string[], games: number[][], k: number, table: TracedGrid, chart: TracedPlot, t: Tracer): number[] {
  const ratings = new Array<number>(names.length).fill(START);
  for (let model = 0; model < names.length; model++) {
    table.setReal(model, RATING, START);
    table.set(model, WINS, 0);
    table.set(model, LOSSES, 0);
    chart.add(names[model], 0, START);
  }
  let biggest = 0.0; // the largest single change so far
  for (let game = 0; game < games.length; game++) {
    const [winner, loser] = games[game];
    t.set('game', `${game + 1}: ${names[winner]} beats ${names[loser]}`);
    const winnerRating = table.getReal(winner, RATING);
    const loserRating = table.getReal(loser, RATING);
    const expected = expectedScore(winnerRating, loserRating);
    const change = k * (1.0 - expected); // the loser's change is k * (0 - (1 - expected)): the same size
    if (expected < 0.4 && change > biggest) {
      biggest = change;
      t.note(
        `Upset: the ratings gave ${names[winner]} a ${Math.trunc(expected * 100.0 + 0.5)}% chance against ` +
          `${names[loser]}, so ${Math.trunc(change + 0.5)} points change hands`,
      );
    }
    ratings[winner] = winnerRating + change;
    ratings[loser] = loserRating - change;
    table.setReal(winner, RATING, ratings[winner]);
    table.set(winner, WINS, table.value(winner, WINS) + 1);
    table.setReal(loser, RATING, ratings[loser]);
    table.set(loser, LOSSES, table.value(loser, LOSSES) + 1);
    chart.add(names[winner], game + 1, ratings[winner]);
    chart.add(names[loser], game + 1, ratings[loser]);
  }
  for (let model = 0; model < names.length; model++) {
    chart.add(names[model], games.length, ratings[model]); // carry every line to the right edge
  }
  return ratings;
}

interface Input {
  models: string[];
  games?: number[][];
  strengths: number[];
  rounds: number;
  seed: number;
  k: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Leader');
  const names = input.models;
  const games = input.games !== undefined ? input.games : drawnGames(input.strengths, input.rounds, new Prng(input.seed));
  const table = t.table('ratings', names, ['rating', 'wins', 'losses']);
  const chart = t.plot('rating after each game', names, 'game', 'rating');
  t.set('K', input.k);
  const ratings = rate(names, games, input.k, table, chart, t);
  let best = 0;
  for (let model = 1; model < names.length; model++) {
    if (ratings[model] > ratings[best]) {
      best = model;
    }
  }
  table.mark(best, RATING, 'done');
  t.note(`After ${games.length} games ${names[best]} leads with a rating of ${Math.trunc(ratings[best] + 0.5)}`);
}
