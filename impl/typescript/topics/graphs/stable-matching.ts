// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
import type { GraphSpec, GridSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/**
 * Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
 *
 * proposerRanks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
 * receiverRanks[r][p] how receiver r ranks proposer p. Both are tables on screen.
 */
class Matchmaking {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly n: number;
  private readonly proposerRanks: TracedGrid;
  private readonly receiverRanks: TracedGrid;
  private readonly choices: number[][];
  private readonly nextChoice: number[]; // how far down their list each proposer has gone
  private readonly partner: number[]; // the node each node is engaged to, or -1

  constructor(g: TracedGraph, t: Tracer, proposerRanks: TracedGrid, receiverRanks: TracedGrid) {
    this.g = g;
    this.t = t;
    this.n = Math.floor(g.size() / 2);
    this.proposerRanks = proposerRanks;
    this.receiverRanks = receiverRanks;
    // Each proposer's receivers, favourite first, read off their row of the table.
    this.choices = [];
    for (let p = 0; p < this.n; p++) {
      this.choices.push(new Array<number>(this.n).fill(0));
    }
    for (let p = 0; p < this.n; p++) {
      for (let r = 0; r < this.n; r++) {
        this.choices[p][proposerRanks.value(p, r) - 1] = r;
      }
    }
    this.nextChoice = new Array<number>(this.n).fill(0);
    this.partner = new Array<number>(g.size()).fill(-1);
  }

  /** Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals. */
  run(): [number[], number] {
    const free = this.t.queue('free', 'g');
    for (let p = 0; p < this.n; p++) {
      free.push(p);
    }
    let proposals = 0;
    while (!free.empty()) {
      const p = free.pop();
      const r = this.choices[p][this.nextChoice[p]]; // the best receiver p has not yet proposed to
      this.nextChoice[p] += 1;
      const receiver = this.n + r;
      const rank = this.proposerRanks.get(p, r);
      this.g.inspect(p, receiver);
      proposals += 1;
      this.t.set('proposals', proposals);
      const offer = this.receiverRanks.get(r, p);
      const current = this.partner[receiver];
      if (current === -1) {
        this.engage(p, r, rank, offer);
        continue;
      }
      const held = this.receiverRanks.get(r, current);
      if (offer < held) {
        // The receiver trades up; the proposer left behind is free again and will try their next choice.
        this.partner[current] = -1;
        this.g.markEdge(current, receiver, 'rejected');
        this.proposerRanks.mark(current, r, 'rejected');
        this.g.markNode(current, 'idle');
        this.g.setValue(current, null);
        free.push(current);
        this.engage(p, r, rank, offer);
      } else {
        this.g.markEdge(p, receiver, 'rejected');
        this.proposerRanks.mark(p, r, 'rejected');
        free.push(p);
      }
    }
    return [this.finish(), proposals];
  }

  /** Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner. */
  private engage(p: number, r: number, rank: number, offer: number): void {
    const receiver = this.n + r;
    this.partner[p] = receiver;
    this.partner[receiver] = p;
    this.g.markEdge(p, receiver, 'frontier');
    this.g.markNode(p, 'visited');
    this.g.markNode(receiver, 'visited');
    this.g.setValue(p, rank);
    this.g.setValue(receiver, offer);
  }

  /** Make the engagements final, and add up how each side ranks its partners. */
  private finish(): number[] {
    let proposerTotal = 0;
    let receiverTotal = 0;
    const matched: number[] = [];
    for (let p = 0; p < this.n; p++) {
      const r = this.partner[p] - this.n;
      matched.push(r);
      this.g.markEdge(p, this.n + r, 'path');
      this.proposerRanks.mark(p, r, 'done');
      this.receiverRanks.mark(r, p, 'done');
      this.g.markNode(p, 'done');
      this.g.markNode(this.n + r, 'done');
      proposerTotal += this.proposerRanks.value(p, r);
      receiverTotal += this.receiverRanks.value(r, p);
    }
    this.t.set("proposers' ranks added up", proposerTotal);
    this.t.set("receivers' ranks added up", receiverTotal);
    return matched;
  }
}

/** Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals. */
export function stableMatching(g: TracedGraph, t: Tracer, proposerRanks: TracedGrid, receiverRanks: TracedGrid): [number[], number] {
  return new Matchmaking(g, t, proposerRanks, receiverRanks).run();
}

interface Input {
  graph: GraphSpec;
  proposer_ranks: GridSpec;
  receiver_ranks: GridSpec;
}

export function run(input: Input, t: Tracer): void {
  const g = t.graph('g', input.graph);
  const proposerRanks = t.grid('proposer ranks', input.proposer_ranks);
  const receiverRanks = t.grid('receiver ranks', input.receiver_ranks);
  stableMatching(g, t, proposerRanks, receiverRanks);
}
