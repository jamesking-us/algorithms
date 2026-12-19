// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
import type { TracedGrid, Tracer } from '#algoviz';

const PLURALITY = 0; // columns of the scores table
const BORDA = 1;
const RUNOFF = 2;
const PAIRWISE = 3;
const ORDINALS = ['1st', '2nd', '3rd', '4th', '5th', '6th'];

/** The candidate with the highest score among those given; ties go to the one listed first. */
function best(scores: number[], candidates: number[]): number {
  let winner = candidates[0];
  for (const c of candidates) {
    if (scores[c] > scores[winner]) {
      winner = c;
    }
  }
  return winner;
}

class Election {
  t: Tracer;
  names: string[];
  counts: number[]; // how many judges cast each kind of ballot
  rankings: number[][]; // each ballot's candidates, best first
  judges: number;
  ballots: TracedGrid;
  scores: TracedGrid;
  marked: [number, number][] = []; // ballot cells that carry a mark
  beaten: boolean[] = [];

  constructor(names: string[], counts: number[], rankings: number[][], extra: string[], t: Tracer) {
    this.t = t;
    this.names = names;
    this.counts = counts;
    this.rankings = rankings;
    this.judges = counts.reduce((a, b) => a + b, 0);
    this.ballots = t.table('ballots', counts.map((n) => `${n} judge${n > 1 ? 's' : ''}`),
      ORDINALS.slice(0, names.length));
    for (const [b, ranking] of rankings.entries()) {
      for (const [place, c] of ranking.entries()) {
        this.ballots.setText(b, place, names[c]);
      }
    }
    this.scores = t.table('scores', names, ['plurality', 'Borda', 'runoff', 'pairwise wins', ...extra]);
  }

  /** Count each ballot for its highest-ranked candidate still in the running. */
  firstChoices(remaining: number[], column: number): number[] {
    const tally = new Array<number>(this.names.length).fill(0);
    for (const c of remaining) {
      this.scores.set(c, column, 0);
    }
    for (const [b, ranking] of this.rankings.entries()) {
      let place = 0;
      while (!remaining.includes(ranking[place])) {
        place += 1;
      }
      const top = ranking[place];
      this.markBallot(b, place, 'frontier');
      tally[top] += this.counts[b];
      this.scores.set(top, column, tally[top]);
    }
    return tally;
  }

  plurality(remaining: number[], column: number): number {
    const tally = this.firstChoices(remaining, column);
    const winner = best(tally, remaining);
    this.scores.mark(winner, column, 'done');
    return winner;
  }

  borda(): number {
    const m = this.names.length;
    const points = new Array<number>(m).fill(0);
    for (let c = 0; c < m; c++) {
      this.scores.set(c, BORDA, 0);
    }
    for (const [b, ranking] of this.rankings.entries()) {
      for (const [place, c] of ranking.entries()) {
        if (place === m - 1) {
          break; // the last place earns nothing
        }
        points[c] += this.counts[b] * (m - 1 - place);
        this.scores.set(c, BORDA, points[c]);
      }
    }
    const winner = best(points, [...Array(m).keys()]);
    this.scores.mark(winner, BORDA, 'done');
    return winner;
  }

  instantRunoff(): number {
    const remaining = [...Array(this.names.length).keys()];
    let roundNumber = 1;
    while (true) {
      this.t.set('runoff round', roundNumber);
      const tally = this.firstChoices(remaining, RUNOFF);
      const leader = best(tally, remaining);
      if (2 * tally[leader] > this.judges || remaining.length === 1) {
        this.scores.mark(leader, RUNOFF, 'done');
        this.t.note(`Runoff round ${roundNumber}: ${this.names[leader]} has ${tally[leader]} of ${this.judges} `
          + 'first choices, a majority');
        return leader;
      }
      let loser = remaining[0];
      for (const c of remaining) {
        if (tally[c] <= tally[loser]) {
          loser = c; // the fewest first choices; a tie removes the one listed last
        }
      }
      remaining.splice(remaining.indexOf(loser), 1);
      this.scores.setText(loser, RUNOFF, `out ${roundNumber}`);
      this.scores.mark(loser, RUNOFF, 'rejected');
      for (const [b, ranking] of this.rankings.entries()) {
        this.markBallot(b, ranking.indexOf(loser), 'rejected');
      }
      this.t.note(`Runoff round ${roundNumber}: no majority, so ${this.names[loser]}, with the fewest first `
        + `choices (${tally[loser]}), is removed and its ballots go to their next choice`);
      roundNumber += 1;
    }
  }

  /** Fill in the head-to-head table and return the candidate who beats every other, or -1. */
  condorcet(pairwise: TracedGrid): number {
    const m = this.names.length;
    const wins = new Array<number>(m).fill(0);
    this.beaten = new Array<boolean>(m).fill(false); // has some candidate beaten this one head to head?
    for (let a = 0; a < m; a++) {
      for (let b = 0; b < m; b++) {
        if (a === b) {
          pairwise.setText(a, b, '-');
          continue;
        }
        let prefer = 0;
        for (const [k, ranking] of this.rankings.entries()) {
          if (ranking.indexOf(a) < ranking.indexOf(b)) {
            prefer += this.counts[k];
          }
        }
        pairwise.set(a, b, prefer);
        if (2 * prefer > this.judges) {
          pairwise.mark(a, b, 'done');
          wins[a] += 1;
          this.beaten[b] = true;
        }
      }
      this.scores.set(a, PAIRWISE, wins[a]);
    }
    for (let a = 0; a < m; a++) {
      if (wins[a] === m - 1) {
        this.scores.mark(a, PAIRWISE, 'done');
        return a;
      }
    }
    return -1;
  }

  markBallot(b: number, place: number, state: string): void {
    this.ballots.mark(b, place, state);
    if (!this.marked.some(([mb, mp]) => mb === b && mp === place)) {
      this.marked.push([b, place]);
    }
  }

  clearBallotMarks(): void {
    for (const [b, place] of this.marked) {
      this.ballots.mark(b, place, 'idle');
    }
    this.marked = [];
  }
}

/** Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler,
 * first find the plurality winner as if that candidate had not stood. */
function elect(names: string[], counts: number[], rankings: number[][], spoiler: number, t: Tracer): number[] {
  const extra = spoiler >= 0 ? [`plurality without ${names[spoiler]}`] : [];
  const election = new Election(names, counts, rankings, extra, t);
  const everyone = [...Array(names.length).keys()];
  let before = -1;
  if (spoiler >= 0) {
    const without = everyone.filter((c) => c !== spoiler);
    before = election.plurality(without, PAIRWISE + 1);
    t.set('plurality winner', names[before]);
    t.note(`Without ${names[spoiler]}, plurality elects ${names[before]}`);
    election.clearBallotMarks();
  }
  const plurality = election.plurality(everyone, PLURALITY);
  t.set('plurality winner', names[plurality]);
  if (spoiler >= 0 && plurality !== before) {
    t.note(`With ${names[spoiler]} standing, plurality elects ${names[plurality]}: a candidate who cannot win `
      + 'has changed the winner by splitting first choices');
  }
  election.clearBallotMarks();
  const borda = election.borda();
  t.set('Borda winner', names[borda]);
  const runoff = election.instantRunoff();
  t.set('runoff winner', names[runoff]);
  election.clearBallotMarks();
  const pairwise = t.table('head to head', names, names);
  const condorcet = election.condorcet(pairwise);
  const summary = `Plurality elects ${names[plurality]}, the Borda count ${names[borda]}, instant runoff ${names[runoff]}`;
  if (condorcet >= 0) {
    t.set('Condorcet winner', names[condorcet]);
    t.note(`${summary}; ${names[condorcet]} beats every other candidate head to head`);
  } else if (election.beaten.every((b) => b)) {
    t.set('Condorcet winner', 'none');
    t.note(`${summary}. Every candidate loses to some other head to head: the majorities form a cycle and `
      + 'there is no Condorcet winner');
  } else {
    t.set('Condorcet winner', 'none');
    t.note(`${summary}. No candidate beats every other head to head, since some pairs tie, so there is no `
      + 'Condorcet winner');
  }
  return [plurality, borda, runoff, condorcet];
}

interface Input {
  candidates: string[];
  ballots: { count: number; ranking: string }[];
  spoiler?: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Counted');
  t.legend('done', 'Wins');
  t.legend('rejected', 'Eliminated');
  const names = input.candidates;
  const counts = input.ballots.map((ballot) => ballot.count);
  const rankings = input.ballots.map((ballot) => [...ballot.ranking].map((ch) => names.indexOf(ch)));
  const spoiler = input.spoiler !== undefined ? names.indexOf(input.spoiler) : -1;
  elect(names, counts, rankings, spoiler, t);
}
