// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const PRE_PREPARE = 0; // columns of the log
const PREPARE_A = 1;
const PREPARE_B = 2;
const COMMIT_A = 3;
const COMMIT_B = 4;
const EXECUTED = 5;
const VIEW_CHANGES = 6;
const DIGESTS = ['a', 'b']; // the two client requests waiting; a came first
const NONE = '-';

class Replicas {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly f: number;
  readonly n: number;
  private readonly tells: (string[] | null)[]; // tells[i] is null for an honest replica, else what faulty i sends each replica
  private readonly log: TracedGrid;
  private readonly prePrepared: string[];
  private readonly prepares: number[][];
  private readonly commits: number[][];
  private readonly prepared: string[];
  readonly executed: string[];
  private labelled: [number, number][] = []; // links that carry a message label

  constructor(g: TracedGraph, t: Tracer, f: number, tells: (string[] | null)[]) {
    this.g = g;
    this.t = t;
    this.f = f;
    this.n = tells.length;
    this.tells = tells;
    this.log = t.table(
      'log',
      Array.from({ length: this.n }, (_, i) => g.label(i)),
      ['pre-prepare', 'prepare a', 'prepare b', 'commit a', 'commit b', 'executed', 'view changes'],
    );
    this.prePrepared = new Array<string>(this.n).fill(NONE);
    this.prepares = Array.from({ length: this.n }, () => [0, 0]);
    this.commits = Array.from({ length: this.n }, () => [0, 0]);
    this.prepared = new Array<string>(this.n).fill(NONE);
    this.executed = new Array<string>(this.n).fill(NONE);
    for (let i = 0; i < this.n; i++) {
      if (this.faulty(i)) {
        g.markNode(i, 'pivot');
      }
    }
  }

  faulty(i: number): boolean {
    return this.tells[i] !== null;
  }

  private send(i: number, j: number, text: string): void {
    this.g.labelEdge(i, j, text);
    if (!this.labelled.some(([a, b]) => (a === i && b === j) || (a === j && b === i))) {
      this.labelled.push([i, j]);
    }
  }

  private clearLinks(): void {
    for (const [i, j] of this.labelled) {
      this.g.labelEdge(i, j, null);
    }
    this.labelled = [];
  }

  /** Replica j logs one more message for the digest; return how many it now has. */
  private count(counts: number[][], column: number, j: number, digest: string): number {
    const d = DIGESTS.indexOf(digest);
    counts[j][d] += 1;
    this.log.set(j, column + d, counts[j][d]);
    return counts[j][d];
  }

  /** Replica i sends a prepare or commit to every other replica: an honest one sends the same
   * digest to all and logs its own, a faulty one sends whatever its script says. */
  private multicast(i: number, kind: string, digest: string, counts: number[][], column: number): void {
    if (!this.faulty(i)) {
      this.count(counts, column, i, digest);
    }
    for (let j = 0; j < this.n; j++) {
      if (j === i) {
        continue;
      }
      const said = !this.faulty(i) ? digest : this.tells[i]![j];
      if (said === NONE) {
        continue;
      }
      this.send(i, j, `${kind} ${said}`);
      if (!this.faulty(j)) {
        this.count(counts, column, j, said);
      }
    }
  }

  /** Pre-prepare, prepare and commit in one view, for sequence number 1. */
  runView(view: number, request: string): void {
    const primary = view % this.n;
    this.t.set('view', view);
    this.t.set('primary', this.g.label(primary));
    if (!this.faulty(primary)) {
      this.g.markNode(primary, 'active');
    }
    // Pre-prepare: the primary proposes a request for sequence number 1.
    this.clearLinks();
    if (!this.faulty(primary)) {
      this.prePrepared[primary] = request;
      this.log.setText(primary, PRE_PREPARE, request);
    }
    for (let j = 0; j < this.n; j++) {
      if (j === primary) {
        continue;
      }
      const said = !this.faulty(primary) ? request : this.tells[primary]![j];
      if (said === NONE) {
        continue;
      }
      this.send(primary, j, `pre-prepare ${said}`);
      if (!this.faulty(j)) {
        this.prePrepared[j] = said;
        this.log.setText(j, PRE_PREPARE, said);
      }
    }
    // Prepare: every backup that has a pre-prepare tells all the others.
    this.clearLinks();
    for (let i = 0; i < this.n; i++) {
      if (i === primary) {
        continue;
      }
      if (this.faulty(i) || this.prePrepared[i] !== NONE) {
        this.multicast(i, 'prepare', this.prePrepared[i], this.prepares, PREPARE_A);
      }
    }
    for (let j = 0; j < this.n; j++) {
      const digest = this.prePrepared[j];
      if (!this.faulty(j) && digest !== NONE && this.prepares[j][DIGESTS.indexOf(digest)] >= 2 * this.f) {
        this.prepared[j] = digest;
        this.g.markNode(j, 'frontier');
      }
    }
    this.summarise(this.prepared, 'prepared', `the pre-prepare and 2f = ${2 * this.f} matching prepares`);
    // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
    this.clearLinks();
    for (let i = 0; i < this.n; i++) {
      if (this.faulty(i) || this.prepared[i] !== NONE) {
        this.multicast(i, 'commit', this.prepared[i], this.commits, COMMIT_A);
      }
    }
    for (let j = 0; j < this.n; j++) {
      const digest = this.prepared[j];
      if (
        !this.faulty(j) &&
        digest !== NONE &&
        this.executed[j] === NONE &&
        this.commits[j][DIGESTS.indexOf(digest)] >= 2 * this.f + 1
      ) {
        this.executed[j] = digest;
        this.log.setText(j, EXECUTED, digest);
        this.g.markNode(j, 'done');
      }
    }
    this.summarise(this.executed, 'executed', `2f + 1 = ${2 * this.f + 1} matching commits`);
  }

  /** Say which honest replicas reached a step, and with which request. */
  private summarise(outcome: string[], verb: string, needs: string): void {
    let said = false;
    for (const digest of DIGESTS) {
      const names: string[] = [];
      for (let j = 0; j < this.n; j++) {
        if (!this.faulty(j) && outcome[j] === digest) {
          names.push(this.g.label(j));
        }
      }
      if (names.length > 0) {
        this.t.note(
          `${names.join(', ')} ${verb} ${digest}: ${names.length === 1 ? 'it has' : 'each has'} ${needs}`,
        );
        said = true;
      }
    }
    if (!said) {
      this.t.note(`No honest replica has ${needs} for one request: none has ${verb} anything`);
    }
  }

  /** Every replica that executed replies to the client, which accepts a result once f + 1
   * replies match. Return the result, or NONE. */
  reply(): string {
    const votes = [0, 0];
    let result = NONE;
    for (let i = 0; i < this.n; i++) {
      if (this.faulty(i) || this.executed[i] === NONE) {
        continue;
      }
      const d = DIGESTS.indexOf(this.executed[i]);
      votes[d] += 1;
      this.t.set('replies', `a: ${votes[0]}, b: ${votes[1]}`);
      if (votes[d] === this.f + 1 && result === NONE) {
        result = this.executed[i];
        this.t.set('client accepts', result);
      }
    }
    return result;
  }

  /** The honest replicas that have not executed ask the next primary to take over. With 2f + 1
   * such messages it starts the next view and re-proposes a request any of them had prepared, or
   * else the oldest waiting request. Return that request, or NONE if the view change stalls. */
  viewChange(view: number): string {
    this.clearLinks();
    const primary = (view + 1) % this.n;
    let votes = 0;
    let carried = NONE;
    for (let i = 0; i < this.n; i++) {
      if (this.faulty(i) || this.executed[i] !== NONE) {
        continue;
      }
      if (i !== primary) {
        this.send(i, primary, `view-change ${view + 1}`);
      }
      if (carried === NONE) {
        carried = this.prepared[i];
      }
      if (!this.faulty(primary)) {
        votes += 1;
        this.log.set(primary, VIEW_CHANGES, votes);
      }
    }
    if (this.faulty(primary)) {
      this.t.note(`${this.g.label(primary)}, the next primary, is faulty and ignores the view change: it stalls`);
      return NONE;
    }
    if (votes < 2 * this.f + 1) {
      this.t.note(
        `Only ${votes} view-change messages reach ${this.g.label(primary)}, fewer than 2f + 1 = ` +
          `${2 * this.f + 1}: the view change stalls`,
      );
      return NONE;
    }
    const request = carried !== NONE ? carried : DIGESTS[0];
    this.t.note(
      `${this.g.label(primary)} has 2f + 1 = ${2 * this.f + 1} view-change messages: it becomes primary ` +
        `of view ${view + 1} and proposes ${request} again`,
    );
    // Everything logged in the old view is dropped; the new view starts clean.
    for (let j = 0; j < this.n; j++) {
      if (this.faulty(j)) {
        continue;
      }
      for (const column of [PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B]) {
        this.log.clear(j, column);
      }
      this.prePrepared[j] = NONE;
      this.prepares[j] = [0, 0];
      this.commits[j] = [0, 0];
      this.prepared[j] = NONE;
      if (this.executed[j] === NONE) {
        this.g.markNode(j, 'idle');
      }
    }
    return request;
  }
}

/** Order one request. Return what each replica executed (NONE for none, and for every faulty one). */
function pbft(g: TracedGraph, t: Tracer, f: number, tells: (string[] | null)[]): string[] {
  const replicas = new Replicas(g, t, f, tells);
  let request = DIGESTS[0];
  let view = 0;
  while (true) {
    replicas.runView(view, request);
    replicas.reply();
    const honest: number[] = [];
    for (let i = 0; i < replicas.n; i++) {
      if (!replicas.faulty(i)) {
        honest.push(i);
      }
    }
    const done = honest.filter((i) => replicas.executed[i] !== NONE);
    if (done.length === honest.length) {
      break;
    }
    if (view === replicas.n - 1) {
      t.note('Every replica has had a turn as primary: give up');
      break;
    }
    t.note(`Some honest replicas have not executed anything when their timers expire: they ask for view ${view + 1}`);
    request = replicas.viewChange(view);
    if (request === NONE) {
      break;
    }
    view += 1;
  }
  const executed = [...replicas.executed];
  const honestResults = executed.filter((digest, i) => !replicas.faulty(i) && digest !== NONE);
  if (honestResults.includes(DIGESTS[0]) && honestResults.includes(DIGESTS[1])) {
    t.note(
      'Honest replicas executed different requests at the same sequence number: with more than f faulty ' +
        'replicas the quorums no longer overlap in an honest one',
    );
  }
  return executed;
}

export function run(
  input: { graph: GraphSpec; f: number; faulty: { replica: string; tells: string[] }[] },
  t: Tracer,
): void {
  t.legend('active', 'Primary');
  t.legend('frontier', 'Prepared');
  t.legend('done', 'Executed');
  t.legend('pivot', 'Byzantine');
  const g = t.graph('replicas', input.graph);
  const n = g.size();
  const tells: (string[] | null)[] = new Array<string[] | null>(n).fill(null);
  for (const liar of input.faulty) {
    const i = Array.from({ length: n }, (_, k) => g.label(k)).indexOf(liar.replica);
    tells[i] = liar.tells;
  }
  pbft(g, t, input.f, tells);
}
