// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
import { Prng, type GraphSpec, type TracedGraph, type TracedGrid, type Tracer } from '#algoviz';

const FOLLOWER = 0;
const CANDIDATE = 1;
const LEADER = 2;
const DOWN = 3;
const VOTED_FOR = 0; // the columns of the servers table
const VOTES = 1;
const TIMEOUT = 2;
const REQUEST = 0; // kinds of message
const VOTE = 1;
const HEARTBEAT = 2;

interface Message {
  kind: number;
  sender: number;
  receiver: number;
  term: number;
  granted: boolean;
  arrives: number;
}

type Crash = [number, number, number];

class Raft {
  private readonly g: TracedGraph;
  private readonly t: Tracer;
  private readonly prng: Prng;
  private readonly timeout: number; // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
  private readonly spread: number;
  private readonly heartbeat: number; // ticks between a leader's heartbeats
  private readonly delay: number; // a message takes 1 .. delay ticks
  private readonly n: number;
  private now = 0;
  private readonly term: number[];
  private readonly role: number[];
  private readonly votedFor: number[];
  private readonly votes: number[];
  private readonly deadline: number[]; // when the election timer fires
  private readonly nextHeartbeat: number[];
  private inFlight: Message[] = []; // in the order they were sent
  private readonly servers: TracedGrid;

  constructor(g: TracedGraph, t: Tracer, prng: Prng, timeout: number, spread: number, heartbeat: number, delay: number) {
    this.g = g;
    this.t = t;
    this.prng = prng;
    this.timeout = timeout;
    this.spread = spread;
    this.heartbeat = heartbeat;
    this.delay = delay;
    this.n = g.size();
    this.term = new Array<number>(this.n).fill(0);
    this.role = new Array<number>(this.n).fill(FOLLOWER);
    this.votedFor = new Array<number>(this.n).fill(-1);
    this.votes = new Array<number>(this.n).fill(0);
    this.deadline = new Array<number>(this.n).fill(0);
    this.nextHeartbeat = new Array<number>(this.n).fill(0);
    this.servers = t.table(
      'servers',
      Array.from({ length: this.n }, (_, i) => g.label(i)),
      ['voted for', 'votes', 'timeout'],
    );
    for (let i = 0; i < this.n; i++) {
      g.setValue(i, 0); // every server starts in term 0
      this.resetTimer(i);
    }
  }

  /** Wait a fresh random time before suspecting the leader is gone. */
  private resetTimer(i: number): void {
    this.deadline[i] = this.now + this.timeout + this.prng.nextInt(this.spread);
    this.servers.set(i, TIMEOUT, this.deadline[i]);
  }

  private send(kind: number, sender: number, receiver: number, granted: boolean = false): void {
    const arrives = this.now + 1 + this.prng.nextInt(this.delay);
    this.inFlight.push({ kind, sender, receiver, term: this.term[sender], granted, arrives });
  }

  /** Server i is in a new term and has not voted in it. */
  private forgetVote(i: number): void {
    const v = this.votedFor[i];
    if (v === -1) {
      return;
    }
    if (v !== i && this.votedFor[v] !== i) {
      this.g.markEdge(i, v, 'idle');
    }
    this.votedFor[i] = -1;
    this.servers.clear(i, VOTED_FOR);
  }

  /** A message carries a newer term: adopt it and become a follower. */
  private adoptTerm(i: number, term: number): void {
    this.term[i] = term;
    this.g.setValue(i, term);
    this.forgetVote(i);
    if (this.role[i] !== FOLLOWER) {
      if (this.role[i] === LEADER) {
        this.resetTimer(i);
      }
      this.role[i] = FOLLOWER;
      this.g.markNode(i, 'idle');
      this.servers.clear(i, VOTES);
    }
  }

  private startElection(i: number): void {
    this.term[i] += 1;
    this.g.setValue(i, this.term[i]);
    this.forgetVote(i);
    this.role[i] = CANDIDATE;
    this.g.markNode(i, 'frontier');
    this.votedFor[i] = i; // a candidate votes for itself
    this.servers.set(i, VOTED_FOR, i + 1);
    this.votes[i] = 1;
    this.servers.set(i, VOTES, 1);
    this.resetTimer(i);
    for (let j = 0; j < this.n; j++) {
      if (j !== i) {
        this.send(REQUEST, i, j);
      }
    }
  }

  private becomeLeader(i: number): void {
    this.role[i] = LEADER;
    this.g.markNode(i, 'done');
    this.servers.clear(i, TIMEOUT); // a leader does not wait for anyone
    this.t.note(`${this.g.label(i)} has ${this.votes[i]} of ${this.n} votes: leader of term ${this.term[i]}`);
    this.nextHeartbeat[i] = this.now;
  }

  private deliver(m: Message): void {
    const r = m.receiver;
    if (this.role[r] === DOWN) {
      return; // lost: nobody is listening
    }
    this.g.inspect(m.sender, r);
    if (m.term > this.term[r]) {
      this.adoptTerm(r, m.term);
    }
    if (m.kind === REQUEST) {
      const granted = m.term === this.term[r] && (this.votedFor[r] === -1 || this.votedFor[r] === m.sender);
      if (granted) {
        this.votedFor[r] = m.sender;
        this.servers.set(r, VOTED_FOR, m.sender + 1);
        this.g.markEdge(r, m.sender, 'tree');
        this.resetTimer(r);
      }
      this.send(VOTE, r, m.sender, granted);
    } else if (m.kind === VOTE) {
      if (this.role[r] === CANDIDATE && m.term === this.term[r] && m.granted) {
        this.votes[r] += 1;
        this.servers.set(r, VOTES, this.votes[r]);
        if (2 * this.votes[r] > this.n) {
          this.becomeLeader(r);
        }
      }
    } else if (m.term === this.term[r]) {
      // a heartbeat from the leader of this term
      if (this.role[r] === CANDIDATE) {
        this.role[r] = FOLLOWER; // someone else won
        this.g.markNode(r, 'idle');
        this.servers.clear(r, VOTES);
      }
      this.resetTimer(r);
    }
  }

  /** Is there anything to see at this tick: a message arriving, a timer firing, a crash? */
  private busy(crashes: Crash[]): boolean {
    for (const m of this.inFlight) {
      if (m.arrives === this.now) {
        return true;
      }
    }
    for (let i = 0; i < this.n; i++) {
      if ((this.role[i] === FOLLOWER || this.role[i] === CANDIDATE) && this.deadline[i] === this.now) {
        return true;
      }
    }
    for (const [, down, up] of crashes) {
      if (down === this.now || up === this.now) {
        return true;
      }
    }
    return false;
  }

  /** One unit of time: crashes and restarts, then messages that arrive, then timers that fire,
   * then heartbeats that are due. */
  tick(crashes: Crash[]): void {
    this.now += 1;
    if (this.busy(crashes)) {
      this.t.set('time', this.now);
    }
    for (const [server, down, up] of crashes) {
      if (down === this.now) {
        this.role[server] = DOWN;
        this.g.markNode(server, 'rejected');
        this.servers.clear(server, VOTES);
        this.servers.clear(server, TIMEOUT);
        this.t.note(`${this.g.label(server)} crashes`);
      } else if (up === this.now) {
        this.role[server] = FOLLOWER; // it remembers its term and its vote, nothing else
        this.g.markNode(server, 'idle');
        this.resetTimer(server);
        this.t.note(`${this.g.label(server)} restarts as a follower in term ${this.term[server]}`);
      }
    }
    const arriving = this.inFlight.filter((m) => m.arrives === this.now);
    this.inFlight = this.inFlight.filter((m) => m.arrives !== this.now);
    for (const m of arriving) {
      this.deliver(m);
    }
    const standing: string[] = [];
    for (let i = 0; i < this.n; i++) {
      if (this.role[i] === FOLLOWER && this.deadline[i] === this.now) {
        standing.push(this.g.label(i));
      }
    }
    if (standing.length === 1) {
      this.t.note(`${standing[0]} hears from no leader before its timeout and stands for election`);
    } else if (standing.length > 0) {
      this.t.note(`${standing.join(', ')} hear from no leader before their timeouts and stand for election`);
    }
    const retrying: string[] = [];
    for (let i = 0; i < this.n; i++) {
      if (this.role[i] === CANDIDATE && this.deadline[i] === this.now) {
        retrying.push(this.g.label(i));
      }
    }
    if (retrying.length > 0) {
      this.t.note(`Split vote: ${retrying.join(', ')} won no majority in time and stand again in a new term`);
    }
    for (let i = 0; i < this.n; i++) {
      if ((this.role[i] === FOLLOWER || this.role[i] === CANDIDATE) && this.deadline[i] === this.now) {
        this.startElection(i);
      }
    }
    for (let i = 0; i < this.n; i++) {
      if (this.role[i] === LEADER && this.nextHeartbeat[i] === this.now) {
        for (let j = 0; j < this.n; j++) {
          if (j !== i) {
            this.send(HEARTBEAT, i, j);
          }
        }
        this.nextHeartbeat[i] = this.now + this.heartbeat;
      }
    }
  }
}

/** Run the cluster for the given number of ticks and return it. crashes lists [server, tick it
 * goes down, tick it comes back]. */
function elect(
  g: TracedGraph,
  t: Tracer,
  seed: number,
  timeout: number,
  spread: number,
  heartbeat: number,
  delay: number,
  ticks: number,
  crashes: Crash[],
): Raft {
  const raft = new Raft(g, t, new Prng(seed), timeout, spread, heartbeat, delay);
  for (let k = 0; k < ticks; k++) {
    raft.tick(crashes);
  }
  return raft;
}

interface Input {
  graph: GraphSpec;
  seed: number;
  timeout: number;
  spread: number;
  heartbeat: number;
  delay: number;
  ticks: number;
  crashes: Crash[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Candidate');
  t.legend('done', 'Leader');
  t.legend('rejected', 'Down');
  t.legend('tree', 'Vote');
  const g = t.graph('cluster', input.graph);
  elect(g, t, input.seed, input.timeout, input.spread, input.heartbeat, input.delay, input.ticks, input.crashes);
}
